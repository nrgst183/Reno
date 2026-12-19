// Geometry of the timeline: where tracks, events and envelopes are, the view, snapping.
#include "timeline_internal.h"
#include <QStyle>
#include <QStyleOptionSlider>

namespace reno {
namespace app {

// A track's height: its own if it has one, else the default for its kind (scaled by Ctrl+Shift+Up/Down), or the smallest
// if minimized.
int TimelineWidget::Impl::trackHeight(const Track& t) const
{
    if (minimized.count(t.id)) return kMinTrackH;
    if (maximized.count(t.id)) return clampTrackH(lanesBottom() - kTopH);
    const int base = t.height > 0 ? t.height : (int)std::lround((t.type == TrackType::Video ? kVideoH : kAudioH) * heightScale);
    return clampTrackH(base);
}

void TimelineWidget::Impl::layout()
{
    ++headerGeneration;
    rows.clear();
    groupRows.clear();
    int y = 0;
    const Project& p = app.project();
    for (size_t k = 0; k < p.tracks.size(); ++k) {
        const uint64_t g = p.tracks[k].trackGroup;
        // (VEGAS: a track group's header row above its tracks; collapsed, the row alone)
        if (g && (k == 0 || p.tracks[k - 1].trackGroup != g)) {
            GroupRow gr;
            gr.group = g;
            gr.y = y;
            gr.h = kGroupH;
            gr.first = gr.last = k;
            while (gr.last + 1 < p.tracks.size() && p.tracks[gr.last + 1].trackGroup == g) ++gr.last;
            groupRows.push_back(gr);
            y += gr.h;
        }
        Row r;
        r.index = (int)k;
        r.id = p.tracks[k].id;
        r.video = p.tracks[k].type == TrackType::Video;
        r.y = y;
        r.h = trackHeight(p.tracks[k]);
        if (r.video && p.tracks[k].layersExpanded && !p.tracks[k].minimized && r.h >= 40) {
            r.h *= 2;
            r.lm = buildLayers(p.tracks[k]);
        }
        if (g && collapsedGroups.count(g)) r.h = 0;
        y += r.h;
        rows.push_back(r);
    }
    busRows.clear();
    if (opt.showBusTracks || opt.showVideoBus) {
        auto add = [&](EnvelopeOwner::Kind kind, uint64_t id, const QString& name, bool video) {
            BusRow b;
            b.owner.kind = kind;
            b.owner.id = id;
            b.name = name;
            b.video = video;
            b.y = y;
            b.h = kBusH;
            y += b.h;
            busRows.push_back(b);
        };
        if (opt.showVideoBus) add(EnvelopeOwner::VideoOut, 0, "Video Output", true);
        if (opt.showBusTracks) {
            add(EnvelopeOwner::Master, 0, "Master", false);
            for (const Bus& b : p.buses) add(EnvelopeOwner::Bus, b.id, QString::fromStdString(b.name.empty() ? std::string("Bus") : b.name), false);
        }
    }
    contentH = y + kBelow;
}

// The A roll, B roll and transition roll of an expanded track (VEGAS 18's Expand Track Layers): an event that starts
// where the
// one before ends, or inside it, goes on the other roll than that one; an event on its own goes on the A roll.
std::shared_ptr<TimelineWidget::Impl::LayerMap> TimelineWidget::Impl::buildLayers(const Track& t) const
{
    auto lm = std::make_shared<LayerMap>();
    const double eps = 0.5 / std::max(1.0, fps());
    const Event* prev = nullptr;
    int prevLayer = 0;
    for (const Event& e : t.events) {
        int layer = 0;
        if (prev && e.start < prev->end() + eps) layer = 1 - prevLayer;
        if (prev && e.start < prev->end() - 1e-9) lm->trans.push_back(std::make_pair(e.start, std::min(prev->end(), e.end())));
        lm->of[e.id] = layer;
        prev = &e;
        prevLayer = layer;
    }
    return lm;
}

int TimelineWidget::Impl::busRowAtY(double y) const
{
    for (size_t k = 0; k < busRows.size(); ++k) {
        const int top = kTopH + busRows[k].y - scrollY;
        if (y >= top && y < top + busRows[k].h) return (int)k;
    }
    return -1;
}

int TimelineWidget::Impl::groupRowAtY(double y) const
{
    for (size_t k = 0; k < groupRows.size(); ++k) {
        const int top = groupTop(groupRows[k]);
        if (y >= top && y < top + groupRows[k].h) return (int)k;
    }
    return -1;
}

// A track group's header row, as VEGAS 18's: the Collapse/Expand triangle at the left (over the grouping lane), the
// name, and Mute / Solo Track Group where the tracks' Mute and Solo buttons are.
TimelineWidget::Impl::GroupRects TimelineWidget::Impl::groupRects(const GroupRow& g) const
{
    GroupRects r;
    const int y = groupTop(g);
    const int br = headerW - kHeaderGap;
    r.all = QRect(0, y, headerW, g.h);
    r.toggle = QRect(kHeaderMargin, y + 3, 14, 14);
    r.solo = QRect(br + 1 - 24, y + 2, 16, 16);
    r.mute = r.solo.translated(-24, 0);
    // (where the tracks' own buttons are when their meters run down the headers' right)
    if (metersOn && meterVertical) {
        bool audio = false;
        const Project& p = app.project();
        for (size_t k = g.first; k <= g.last && k < p.tracks.size(); ++k) audio = audio || p.tracks[k].type == TrackType::Audio;
        if (audio) {
            r.solo.translate(-16, 0);
            r.mute.translate(-16, 0);
        }
    }
    r.name = QRect(r.toggle.right() + 4, y + 2, std::max(0, r.mute.left() - 6 - (r.toggle.right() + 4)), g.h - 4);
    return r;
}

int TimelineWidget::Impl::rowAtY(double y) const
{
    for (size_t k = 0; k < rows.size(); ++k)
        if (y >= rowTop(rows[k]) && y < rowTop(rows[k]) + rows[k].h) return (int)k;
    return -1;
}

QRectF TimelineWidget::Impl::eventRect(const Row& r, const Event& e) const
{
    // on whole pixels, the pixel a time falls in (as the ruler's marks and the cursor are drawn), so an event
    // starting at a mark or the cursor starts on that very pixel and events that meet share no pixel; a rectangle
    // with fractional edges would be filled from the nearest pixel edge, up to a pixel off
    const double x0 = std::floor(xAtF(e.start)), x1 = std::floor(xAtF(e.end()));
    if (r.lm) {
        const auto it = r.lm->of.find(e.id);
        const int layer = it == r.lm->of.end() ? 0 : it->second;
        const double hl = layerH(r);
        return QRectF(x0, rowTop(r) + 1.0 + layer * hl, std::max(1.0, x1 - x0), hl - 1.0);
    }
    return QRectF(x0, rowTop(r) + 1.0, std::max(1.0, x1 - x0), r.h - 2.0);
}

QRectF TimelineWidget::Impl::menuButtonRect(const QRectF& ev) const
{
    const double th = eventTitleH(ev);
    if (th > 0) {
        const double sz = std::min((double)kEventButton, th - 1.0);
        return QRectF(ev.right() - 3.0 - sz, ev.top() + (th - sz) / 2.0, sz, sz);
    }
    return QRectF(ev.right() - 4.0 - kEventButton, ev.bottom() - 3.0 - kEventButton, kEventButton, kEventButton);
}

QString TimelineWidget::Impl::gainText(bool video, double gain)
{
    if (video) return QString::fromStdString(strfmt("Opacity is %.0f%%", gainFraction(gain) * 100.0));
    if (gain <= 1e-5) return QString("Gain is -Inf dB");
    return QString::fromStdString(strfmt("Gain is %.1f dB", 20.0 * std::log10(gain)));
}

TimelineWidget::Impl::HeaderRects TimelineWidget::Impl::headerRects(const Row& r) const
{
    HeaderRects h = vegasHeaderRects(r);
    if (!r.video && app.project().settings.surround()) placeSurround(h);
    return h;
}

// A 5.1 project: an audio track's header shows its surround panner as a small square at its right, from the level
// slider's row down (where the pan slider was; VEGAS's 5.1 header has no pan slider); the level slider gets shorter.
// Only on a header tall and wide enough for the square and a usable level slider.
void TimelineWidget::Impl::placeSurround(HeaderRects& h) const
{
    if (h.level.isEmpty()) return;
    const int top = h.level.top() - 2;
    const int side = std::min(40, h.body.bottom() - 2 - top);
    if (side < 16) return;
    const QRect sq(h.body.right() - 6 - side + 1, top, side, side);
    QRect level = h.level;
    if (!h.pan.isEmpty()) level = QRect(h.levelValue.left() + 6, h.pan.top(), sq.left() - 12 - (h.levelValue.left() + 6), h.pan.height());
    else level.setRight(sq.left() - 12);
    if (level.width() < 30) return;
    h.level = level;
    h.surround = sq;
    h.pan = h.panValue = QRect();
}

TimelineWidget::Impl::HeaderRects TimelineWidget::Impl::vegasHeaderRects(const Row& r) const
{
    HeaderRects h;
    const int y = rowTop(r);
    const Track* tk = trackOf(r);
    h.all = QRect(0, y, headerW, r.h);
    int br = headerW - kHeaderGap;
    // a track in a group: the grouping lane down the left first; a compositing child: nested in its parents' headers
    // (VEGAS 18 draws the child's colored strip inside the parent's), as far as leaves the body room
    int ind = 0;
    if (tk && tk->trackGroup) {
        h.groupLane = QRect(kHeaderMargin, y, kGroupLaneW - 1, r.h);
        ind += kGroupLaneW;
    }
    if (tk && r.video) ind += std::min(compositeDepth(*tk), 4) * kCompositeIndent;
    ind = std::max(0, std::min(ind, br - kHeaderMargin - kStripW - 1 - 90));
    h.indent = ind;
    h.strip = QRect(kHeaderMargin + ind, y + 1, kStripW, r.h - 1);
    h.menu = QRect(kHeaderMargin + ind + 3, y + 4, 17, 15);
    const int bx = kHeaderMargin + ind + kStripW + 1;
    h.body = QRect(bx, y + 1, br - bx, r.h - 1);
    if (r.h < kMinTrackH + 4) {
        int l2 = br - 1;
        if (!buttonHidden(r.video, "solo")) { h.solo = QRect(l2 - 20, y + 4, 16, 16); l2 = h.solo.left(); }
        if (!buttonHidden(r.video, "mute")) { h.mute = QRect(l2 - 20, y + 4, 16, 16); l2 = h.mute.left(); }
        h.name = QRect(bx + 4, y + 3, std::max(0, l2 - 4 - (bx + 4)), 17);
        return h;
    }
    // the output meter of an audio track (VEGAS 18): down the header's right side, or (Vertical off) a row of its own
    // under the name, which moves the rows below it down
    int down = 0;
    if (!r.video && metersOn) {
        if (meterVertical) {
            h.meter = QRect(br - 13, y + 2, 12, r.h - 4);
            br -= 16;
        } else if (r.h >= 60) {
            h.meterVertical = false;
            down = 14;
        }
    }
    int left = br + 1;
    if (!buttonHidden(r.video, "solo")) { h.solo = QRect(left - 24, y + 4, 16, 16); left = h.solo.left(); }
    if (!buttonHidden(r.video, "mute")) { h.mute = QRect(left - 24, y + 4, 16, 16); left = h.mute.left(); }
    const int nameRoom = 56;
    if (!r.video && !buttonHidden(false, "arm") && (left - 24 - (bx + 4) >= nameRoom || app.armedTracks.count(r.id) != 0)) {
        h.arm = QRect(left - 24, y + 4, 16, 16);
        left = h.arm.left();
    }
    if (left - 24 - (bx + 4) >= nameRoom) {
        if (!buttonHidden(r.video, "fx")) {
            // (an audio track's FX button has its arrow beside it: FX Automation...)
            const int arrow = r.video ? 0 : 8;
            h.fx = QRect(left - 24 - arrow, y + 4, 16, 16);
            if (arrow) h.fxArrow = QRect(h.fx.right() + 1, y + 4, arrow, 16);
            left = h.fx.left();
        }
        if (r.video && !buttonHidden(true, "motion") && left - 24 - (bx + 4) >= nameRoom) {
            h.motion = QRect(left - 24, y + 4, 16, 16);
            left = h.motion.left();
        }
        if (!buttonHidden(r.video, "auto") && left - 24 - (bx + 4) >= nameRoom) {
            h.autoBtn = QRect(left - 24, y + 4, 16, 16);
            left = h.autoBtn.left();
        }
    }
    int nameX = bx + 4;
    // a compositing parent: Parent Motion and Parent Composite Mode before the name (VEGAS 18 manual p266)
    if (r.video && tk && hasCompositeChildren(*tk) && left - 6 - (bx + 42) >= 24) {
        h.parentMotion = QRect(bx + 3, y + 4, 16, 16);
        h.parentComp = QRect(bx + 21, y + 4, 16, 16);
        nameX = bx + 42;
    }
    h.name = QRect(nameX, y + 3, std::max(0, left - 6 - nameX), 17);
    if (!h.meterVertical) {
        h.meterCaption = QRect(bx + 8, y + 23, 22, 11);
        h.meter = QRect(bx + 30, y + 24, std::max(10, br - 6 - (bx + 30)), 9);
    }
    // (VEGAS: "Vol:  0,0 dB" / "Pan:  Center" / "Level:  100,0 %", then the slider; on a narrow header the values alone)
    const int capW = r.video ? 34 : 24, kMinSlider = 44;
    const bool captions = br - 20 - (bx + 8 + capW + 52) >= kMinSlider;
    const int valueX = captions ? bx + 8 + capW : bx + 10, sliderX = captions ? valueX + 52 : bx + 67;
    if (r.h >= 46 + down) {
        const int ly = y + 27 + down;
        if (captions) h.levelCaption = QRect(bx + 8, ly, capW, 12);
        if (r.video && !captions) {
            h.level = QRect(bx + 19, ly, br - 20 - (bx + 19), 12);
        } else {
            h.levelValue = QRect(valueX, ly, 50, 12);
            h.level = QRect(sliderX, ly, br - 20 - sliderX, 12);
        }
    }
    if (!r.video && r.h >= 66 + down) {
        const int py = y + 49 + down;
        if (captions) h.panCaption = QRect(bx + 8, py, capW, 12);
        h.panValue = QRect(valueX, py, 50, 12);
        h.pan = QRect(sliderX, py, br - 20 - sliderX, 12);
    }
    if (r.video && tk && tk->automation && r.h >= 66) h.fade = QRect(bx + 19, y + 49, br - 20 - (bx + 19), 12);
    // the multipurpose send row (VEGAS 18, under Pan when the project has busses or assignable FX): the button that
    // chooses which send it shows ("Bus A:"), its value where there is room, the slider, Pre/Post at the right
    int ioY = y + 69 + down;
    if (!r.video && tk && r.h >= 88 + down && !sendTargets().empty()) {
        const int sy = y + 71 + down;
        const bool wide = br - bx >= 200;
        h.sendLabel = QRect(bx + 6, sy - 2, captions ? 42 : 36, 16);
        h.sendPrePost = wide ? QRect(br - 6 - 48, sy - 2, 48, 16) : QRect(br - 4 - 30, sy - 2, 30, 16);
        int sx = h.sendLabel.right() + 11;
        if (captions) {
            h.sendValue = QRect(h.sendLabel.right() + 5, sy, 46, 12);
            sx = std::max(h.level.isEmpty() ? 0 : h.level.left(), h.sendValue.right() + 10);
        }
        h.send = QRect(sx, sy, h.sendPrePost.left() - 10 - sx, 12);
        if (h.send.width() < 12) h.send = QRect();
        ioY = y + 93 + down;
    }
    if (!r.video && r.h >= ioY - y + 21) {
        h.phase = QRect(bx + 6, ioY, 16, 16);
        h.bus = QRect(bx + 28, ioY, std::max(30, std::min(90, br - bx - 34 - (h.autoBtn.isEmpty() ? 22 : 0))), 16);
    }
    if (h.autoBtn.isEmpty() && r.video && !h.level.isEmpty() && !buttonHidden(true, "auto")) {
        h.autoBtn = QRect(bx + 1, h.level.top() - 2, 16, 16);
        if (!h.levelCaption.isEmpty()) {
            // (the button goes before the caption: everything moves along)
            h.levelCaption.translate(12, 0);
            h.levelValue.translate(12, 0);
            h.level.setLeft(h.level.left() + 12);
        } else h.level.setLeft(h.level.left() + 6);
        if (!h.fade.isEmpty()) h.fade.setLeft(h.fade.left() + 6);
    }
    // a video track's compositing buttons at the right of its Level row (VEGAS 18 manual p349-351): Compositing Mode,
    // Make Compositing Child, Make Compositing Parent; on a narrow header the mode alone, or none
    if (r.video && !h.level.isEmpty()) {
        const int step = 18, right = br - 1;
        if (right - 3 * step - 10 - h.level.left() >= 30) {
            h.compParent = QRect(right - step + 2, h.level.top() - 2, 16, 16);
            h.compChild = h.compParent.translated(-step, 0);
            h.compMode = h.compChild.translated(-step, 0);
        } else if (right - step - 10 - h.level.left() >= 30) {
            h.compMode = QRect(right - step + 2, h.level.top() - 2, 16, 16);
        }
        if (!h.compMode.isEmpty()) {
            h.level.setRight(std::min(h.level.right(), h.compMode.left() - 10));
            if (!h.fade.isEmpty()) h.fade.setRight(h.level.right());
        }
    }
    if (h.autoBtn.isEmpty() && !buttonHidden(false, "auto") && !h.bus.isEmpty() && h.bus.right() + 22 < br) h.autoBtn = QRect(h.bus.right() + 6, h.bus.top(), 16, 16);
    return h;
}

void TimelineWidget::Impl::setHeaderWidth(int w)
{
    w = clampHeaderW(std::min(w, q->width() - 120));
    if (w == headerW) return;
    const double t = viewStart;
    headerW = w;
    viewStart = t;
    updateBars();
    q->update();
    QSettings().setValue("timeline/headerWidth", headerW);
    if (q->onHeaderWidthChanged) q->onHeaderWidthChanged(headerW);
}

void TimelineWidget::Impl::updateBars()
{
    const int w = q->width(), h = q->height();
    const int visH = std::max(0, h - kTopH - kBar);
    const bool overflow = contentH > visH && visH > 30;
    const int vw = viewW();
    hbar->setGeometry(headerW, h - kBar, std::max(0, w - 3 * kBar - headerW), kBar);
    zoomInButton->setGeometry(w - 3 * kBar, h - kBar, kBar, kBar);
    zoomOutButton->setGeometry(w - 2 * kBar, h - kBar, kBar, kBar);
    zoomToolButton->setGeometry(w - kBar, h - kBar, kBar, kBar);
    vbar->setGeometry(w - kBar, kLoopTop, kBar, std::max(0, h - 3 * kBar - kLoopTop));
    tallerButton->setGeometry(w - kBar, h - 3 * kBar, kBar, kBar);
    markerToolButton->setGeometry(w - kBar, kMarkerTop, kBar, std::min(kBar, kMarkerH));
    shorterButton->setGeometry(w - kBar, h - 2 * kBar, kBar, kBar);
    // The whole the groove stands for: the project's length (not the cursor or a time selection set past it, so
    // moving those doesn't resize the handle), or the view itself when it extends past that (zoomed out, scrolled on,
    // an event dragged past the end). So the handle is always the view's span as a part of that and starts where the
    // view does.
    const double viewSeconds = vw / pps;
    const double projLen = app.project().length();
    double total = std::max(projLen > 0 ? projLen : 30.0 * 1.04, viewStart + viewSeconds);
    if (hbar->isSliderDown() && hbarTotal > 0) total = std::max(hbarTotal, viewStart + viewSeconds);
    // while an end of the scroll box is dragged the whole is kept as it was at the press so the box's end stays under
    // the pointer (barEdgeDrag); after it the bar is as the view is
    if (barZoom.active && !barZoom.vertical) total = std::max(barZoom.total0, viewStart + viewSeconds);
    // VEGAS's scroll box (measured from VEGAS Pro 18): never shorter than
    // kHBarMinBox pixels; the rest of the groove is the time scale. The box is kHBarMinBox + (groove - kHBarMinBox) x
    // view / whole long and starts at (groove - kHBarMinBox) x view start / whole. Qt's bar is made to draw exactly
    // that: its page is chosen so its proportional box comes out that long, and its value runs over the view starts.
    QStyleOptionSlider so;
    so.initFrom(hbar);
    so.orientation = Qt::Horizontal;
    so.minimum = 0; so.maximum = 1; so.pageStep = 1;
    const double groove = std::max(1, hbar->style()->subControlRect(QStyle::CC_ScrollBar, &so, QStyle::SC_ScrollBarGroove, hbar).width());
    const double share = total > 1e-12 ? clampd(viewSeconds / total, 0.0, 1.0) : 1.0;
    const double boxShare = std::min(1.0, (kHBarMinBox + (groove - kHBarMinBox) * share) / groove);
    hbarTotal = total;
    hbarSpan = std::max(0.0, total - viewSeconds);
    QSignalBlocker b1(hbar), b2(vbar);
    if (hbarSpan * pps < 0.5 || boxShare >= 0.9999) {
        hbarSpan = 0;
        hbar->setRange(0, 0);
        hbar->setPageStep(kHBarRange);
        hbar->setValue(0);
    } else {
        const double page = std::min(1.0e9, kHBarRange * boxShare / (1.0 - boxShare));
        hbar->setRange(0, kHBarRange);
        hbar->setPageStep(std::max(1, (int)std::lround(page)));
        hbar->setSingleStep(std::max(1, (int)std::lround(kHBarRange * (viewSeconds / 20.0) / hbarSpan)));
        hbar->setValue((int)std::lround(clampd(viewStart / hbarSpan, 0.0, 1.0) * kHBarRange));
    }
    vbar->setRange(0, overflow ? std::max(0, contentH - visH) : 0);
    vbar->setPageStep(visH);
    vbar->setSingleStep(24);
    scrollY = std::min(std::max(scrollY, 0), vbar->maximum());
    vbar->setValue(scrollY);
    placeNameEdit();
}

void TimelineWidget::Impl::barEdgeDrag(bool vertical, int phase, int edge, double pos, double len)
{
    if (len < 8) return;
    if (!vertical) {
        const double vw = viewW();
        const double minS = vw / maxPps(), maxS = vw / minPps();
        if (phase == 0) {
            barZoom = BarZoom();
            barZoom.active = true;
            barZoom.pos0 = pos;
            barZoom.viewStart0 = viewStart;
            barZoom.viewEnd0 = viewStart + vw / pps;
            barZoom.total0 = hbarTotal;
            barZoom.scale = barZoom.total0 / std::max(1.0, len - kHBarMinBox);
            return;
        }
        if (!barZoom.active) return;
        if (phase == 2) {
            barZoom.active = false;
            updateBars();
            q->update();
            return;
        }
        const double moved = (pos - barZoom.pos0) * barZoom.scale;
        double newStart = barZoom.viewStart0, newS;
        if (edge == 0) {
            const double end = barZoom.viewEnd0;
            newStart = clampd(barZoom.viewStart0 + moved, std::max(0.0, end - maxS), std::max(0.0, end - minS));
            newS = end - newStart;
        } else {
            newS = clampd(barZoom.viewEnd0 + moved - barZoom.viewStart0, minS, maxS);
        }
        pps = clampd(vw / std::max(newS, 1e-9), minPps(), maxPps());
        viewStart = std::max(0.0, newStart);
        updateBars();
        q->update();
        return;
    }
    if (phase == 0) {
        barZoom = BarZoom();
        barZoom.active = true;
        barZoom.vertical = true;
        barZoom.pos0 = pos;
        barZoom.visH = std::max(1, lanesBottom() - kTopH);
        barZoom.contentTop = scrollY;
        barZoom.contentBottom = scrollY + barZoom.visH;
        barZoom.totalH = contentH;
        barZoom.scale = (double)std::max(contentH, barZoom.visH) / len;
        for (const Row& r : rows) barZoom.tracksH += r.h;
        for (const Track& t : app.project().tracks) barZoom.heights[t.id] = trackHeight(t);
        return;
    }
    if (!barZoom.active) return;
    if (phase == 2) {
        barZoom.active = false;
        if (barZoom.changed) app.endDrag("Zoom Track Height");
        updateBars();
        return;
    }
    const double T = barZoom.tracksH;
    if (!(T > 0)) return;
    const double moved = (pos - barZoom.pos0) * barZoom.scale;
    const double span = std::max(1.0, barZoom.visH + (edge == 1 ? moved : -moved));
    const double u = barZoom.visH / span - 1.0;
    const double f = clampd(1.0 + u, 0.1, 40.0);
    if (!barZoom.changed) {
        minimized.clear();
        maximized.clear();
        app.beginDrag();
        barZoom.changed = true;
    }
    const std::map<uint64_t, int>& base = barZoom.heights;
    app.dragUpdate([&](Project& pr) {
        for (Track& t : pr.tracks) {
            auto it = base.find(t.id);
            if (it == base.end()) continue;
            const int def = t.type == TrackType::Video ? kVideoH : kAudioH;
            const int h = clampTrackH((int)std::lround(it->second * f));
            t.height = h == def ? 0 : h;
        }
    }, true);
    layout();
    double T2 = 0;
    for (const Row& r : rows) T2 += r.h;
    const double u2 = T2 / T - 1.0;
    double sy;
    if (edge == 1) sy = barZoom.contentTop + u2 * std::min(barZoom.contentTop, T);
    else sy = barZoom.contentBottom + u2 * std::min(barZoom.contentBottom, T) - barZoom.visH;
    scrollY = (int)std::lround(std::max(0.0, sy));
    updateBars();
    placeNameEdit();
    q->update();
}

void TimelineWidget::Impl::setViewStart(double t)
{
    const double was = viewStart;
    viewStart = std::max(0.0, t);
    updateBars();
    viewMoved(was, scrollY);
}

void TimelineWidget::Impl::setScrollY(int y)
{
    const int was = scrollY;
    scrollY = y;
    updateBars();
    viewMoved(viewStart, was);
}

// The view starts at 't' (playback keeping the cursor in view): put on a whole pixel (on a screen scaled by a fraction,
// a step of whole device pixels: two pixels at 150%, four at 125%) from where it is, so what is drawn can be moved.
void TimelineWidget::Impl::scrollViewTo(double t)
{
    t = std::max(0.0, t);
    int step = 1;
    const double dpr = q->devicePixelRatioF();
    while (step < 8 && std::fabs(step * dpr - std::round(step * dpr)) > 1e-6) ++step;
    const double from = viewStart * pps;
    double px = std::floor(t * pps + 0.5);
    if (step > 1 && std::fabs(from - std::round(from)) < 1e-6) px = std::round(from) + std::round((px - std::round(from)) / step) * step;
    setViewStart(std::max(0.0, px) / pps);
}

// The view was scrolled from (oldStart, oldScrollY) to where it is now, at the same zoom. Scrolled by whole pixels
// one way, what is drawn is moved across (QWidget::scroll) and only what came into view is painted, plus the few
// things that stay put as the view moves (the top bars' numbers and names, event names running past the left edge, a
// strip at each side). Otherwise everything is painted again.
void TimelineWidget::Impl::viewMoved(double oldStart, int oldScrollY)
{
    const double dxF = (oldStart - viewStart) * pps;
    const int dy = oldScrollY - scrollY;
    if (dxF == 0 && dy == 0) return;
    const double dxR = std::floor(dxF + 0.5);
    const bool whole = std::fabs(dxF - dxR) < 1e-6;
    const int dx = (int)dxR;
    const QRect lanes = lanesRect();
    const bool overlays = drop.kind != DropKind::None || !envLabel.isEmpty() || rows.empty() ||
                          ((drag.kind == Drag::RubberBand || drag.kind == Drag::EnvBand || drag.kind == Drag::ZoomRange) && drag.started) ||
                          (trackListFocus && q->hasFocus() && dy != 0);
    const bool denseNow = countDense();
    if (!whole || (dx != 0 && dy != 0) || std::abs(dx) >= lanes.width() - 80 || std::abs(dy) >= lanes.height() - 20 || overlays ||
        denseNow != dense || !q->isVisible()) {
        q->update();
        return;
    }
    if (dx != 0) {
        q->scroll(dx, 0, lanes);
        QRegion more(QRect(headerW, 0, viewW(), kTopH));
        more |= QRect(lanes.left(), lanes.top(), 48, lanes.height());
        // an event running past the right edge is drawn by how much of it shows (narrow, its name elided at the edge,
        // its link mark only with room for it): what was drawn near the right edge and has been moved in from it is
        // drawn again
        const int right = 64 + std::max(0, -dx);
        more |= QRect(lanes.right() + 1 - right, lanes.top(), right, lanes.height());
        // the events that run past the left edge (before or now) keep their names to it: one strip down all the tracks
        // as wide as the widest of those (one piece to paint rather than one per track)
        const Project& pr = app.project();
        const double edges[2] = {oldStart, viewStart};
        double widest = 0;
        for (const Row& r : rows) {
            const int y = rowTop(r);
            if (y + r.h <= lanes.top() || y > lanes.bottom()) continue;
            const std::vector<Event>& ev = pr.tracks[(size_t)r.index].events;
            double reach = 0;
            for (double edge : edges) {
                const std::pair<size_t, size_t> range = eventRange((size_t)r.index, edge, edge);
                for (size_t k = range.first; k < range.second; ++k) {
                    const Event& e = ev[k];
                    if (!(e.start < edge && e.end() > edge)) continue;
                    const double kept = opt.showTakeInfo ? 640.0 : 40.0 + titleWidth(e);
                    reach = std::max(reach, std::min({(e.end() - viewStart) * pps, (double)viewW(), kept}));
                }
            }
            if (reach >= 12.0) widest = std::max(widest, reach);
        }
        if (widest > 0) more |= QRect(lanes.left(), lanes.top(), (int)std::ceil(std::min(widest, 640.0)) + std::abs(dx) + 4, lanes.height());
        q->update(more);
    } else {
        q->scroll(0, dy, QRect(0, lanes.top(), lanesRight(), lanes.height()));
    }
    dense = denseNow;
}

void TimelineWidget::Impl::setZoom(double newPps, double anchorTime, double anchorX)
{
    pps = clampd(newPps, minPps(), maxPps());
    viewStart = std::max(0.0, anchorTime - (anchorX - headerW) / pps);
    updateBars();
    q->update();
}

// Zooming (the Up/Down keys, the zoom buttons, the mouse wheel) centres on the playhead, as in VEGAS (near the
// project's start, where the view can't scroll further left, it stays as near the middle as it can).
void TimelineWidget::Impl::zoomBy(double factor)
{
    setZoom(pps * factor, app.cursor(), headerW + viewW() * 0.5);
}

void TimelineWidget::Impl::zoomLarge(bool in)
{
    if (in && app.timeSel()) {
        const double len = app.loopEnd - app.loopStart;
        pps = clampd(viewW() / (len * 1.1), minPps(), maxPps());
        setViewStart(app.loopStart - len * 0.05);
        return;
    }
    zoomBy(in ? 4.0 : 0.25);
}

void TimelineWidget::Impl::zoomTracks(int a, int b)
{
    if (a < 0 || b < a || b >= (int)rows.size()) return;
    const Project& p = app.project();
    double sum = 0;
    for (int k = a; k <= b; ++k) sum += rows[(size_t)k].h;
    const double avail = std::max(1, lanesBottom() - kTopH);
    if (!(sum > 0)) return;
    const double f = clampd(avail / sum, 0.1, 40.0);
    minimized.clear();
    maximized.clear();
    std::map<uint64_t, int> next;
    for (const Track& t : p.tracks) {
        const int def = t.type == TrackType::Video ? kVideoH : kAudioH;
        const int h = clampTrackH((int)std::lround(trackHeight(t) * f));
        const int value = h == def ? 0 : h;
        if (value != t.height) next[t.id] = value;
    }
    if (!next.empty())
        app.edit("Zoom Track Height", [&](Project& pr) {
            for (Track& t : pr.tracks) {
                auto it = next.find(t.id);
                if (it != next.end()) t.height = it->second;
            }
        }, true);
    layout();
    updateBars();
    if (a <(int)rows.size()) setScrollY(rows[(size_t)a].y);
    q->update();
}

void TimelineWidget::Impl::zoomToFit()
{
    if (q->width() <= headerW + 40) { fitWanted = true; return; }
    fitWanted = false;
    const double len = app.project().length();
    pps = viewW() / ((len > 0 ? len : 30.0) * 1.04);
    pps = std::min(pps, maxPps());
    viewStart = 0;
    updateBars();
    q->update();
}

void TimelineWidget::Impl::scrollToCursor()
{
    const double x = xAtF(app.cursor());
    const double viewSeconds = viewW() / pps;
    if (x > lanesRight() - 1) setViewStart(app.cursor() - viewSeconds * 0.9);
    else if (x < headerW) setViewStart(app.cursor() - viewSeconds * 0.1);
}

const Event* TimelineWidget::Impl::fadesFrom(const Track& tr, const Event& e)
{
    const Event* best = nullptr;
    for (const Event& o : tr.events) {
        if (o.id == e.id) continue;
        const bool first = o.start < e.start || (o.start == e.start && o.id < e.id);
        if (first && o.end() > e.start && o.end() < e.end())
            if (!best || o.end() > best->end()) best = &o;
    }
    return best;
}

// fadesFrom for every event of a track at once (by index into tr.events; null where none), for drawing a track of
// thousands of events zoomed out, where asking one by one would scan the track thousands of times. Same answers: the
// events before an event (by start, then id) are swept through keeping their ends; the one wanted is the latest end
// inside the event.
void TimelineWidget::Impl::fadesFromAll(const Track& tr, std::vector<const Event*>& out)
{
    const size_t n = tr.events.size();
    out.assign(n, nullptr);
    std::vector<size_t> order(n);
    for (size_t k = 0; k < n; ++k) order[k] = k;
    auto before = [&](size_t a, size_t b) {
        const Event& x = tr.events[a];
        const Event& y = tr.events[b];
        return x.start < y.start || (x.start == y.start && x.id < y.id);
    };
    std::sort(order.begin(), order.end(), before);
    std::set<std::pair<double, size_t>> ends;
    for (size_t i = 0; i < n;) {
        size_t j = i + 1;
        while (j < n && !before(order[i], order[j]) && !before(order[j], order[i])) ++j;
        for (size_t k = i; k < j; ++k) {
            const Event& e = tr.events[order[k]];
            auto it = ends.lower_bound(std::make_pair(e.end(), (size_t)0));
            if (it == ends.begin()) continue;
            --it;
            if (!(it->first > e.start)) continue;
            auto first = ends.lower_bound(std::make_pair(it->first, (size_t)0));
            out[order[k]] = tr.events[first->second].id != e.id ? &tr.events[first->second] : fadesFrom(tr, e);
        }
        for (size_t k = i; k < j; ++k) ends.insert(std::make_pair(tr.events[order[k]].end(), order[k]));
        i = j;
    }
}

void TimelineWidget::Impl::ensureIndex(bool thorough) const
{
    const Project& p = app.project();
    bool ok = indexValid && indexRevision == app.revision() && evIndex.size() == p.tracks.size();
    if (ok && !thorough) return;
    for (size_t t = 0; ok && t < p.tracks.size(); ++t) ok = evIndex[t].count == p.tracks[t].events.size();
    if (ok) return;
    evIndex.assign(p.tracks.size(), TrackIndex());
    for (size_t t = 0; t < p.tracks.size(); ++t) {
        const std::vector<Event>& ev = p.tracks[t].events;
        TrackIndex& ix = evIndex[t];
        ix.count = ev.size();
        ix.maxEnd.resize(ev.size());
        double m = -1e300;
        for (size_t k = 0; k < ev.size(); ++k) {
            const double end = ev[k].end();
            if (end > m) m = end;
            ix.maxEnd[k] = m;
            if (!(ev[k].start == ev[k].start) || !(end == end) || (k > 0 && ev[k].start < ev[k - 1].start)) ix.sorted = false;
        }
    }
    mediaIndex.clear();
    for (size_t k = 0; k < p.media.size(); ++k) mediaIndex.emplace(p.media[k].id, k);
    mediaKeyOf.clear();
    eventPlaces.clear();
    indexRevision = app.revision();
    indexValid = true;
}

// The events of track 't' (an index into the project's tracks) that can reach into [from, to]: indices [first, last)
// into its events, in their order. Those in that range that end before 'from' still have to be passed over (an
// earlier, longer event keeps the range open).
std::pair<size_t, size_t> TimelineWidget::Impl::eventRange(size_t t, double from, double to) const
{
    ensureIndex();
    const std::vector<Event>& ev = app.project().tracks[t].events;
    const TrackIndex& ix = evIndex[t];
    if (!ix.sorted) return {0, ev.size()};
    const size_t a = (size_t)(std::lower_bound(ix.maxEnd.begin(), ix.maxEnd.end(), from) - ix.maxEnd.begin());
    const size_t b = (size_t)(std::upper_bound(ev.begin(), ev.end(), to, [](double v, const Event& e) { return v < e.start; }) - ev.begin());
    return {a, std::max(a, b)};
}

const MediaItem* TimelineWidget::Impl::mediaOf(uint64_t id) const
{
    ensureIndex();
    const Project& p = app.project();
    auto it = mediaIndex.find(id);
    if (it != mediaIndex.end() && it->second < p.media.size() && p.media[it->second].id == id) return &p.media[it->second];
    return it == mediaIndex.end() ? nullptr : p.findMedia(id);
}

const Event* TimelineWidget::Impl::fadeSource(size_t t, size_t k) const
{
    ensureIndex();
    const Track& tr = app.project().tracks[t];
    const Event& e = tr.events[k];
    TrackIndex& ix = evIndex[t];
    if (ix.sorted) {
        const size_t a = (size_t)(std::upper_bound(ix.maxEnd.begin(), ix.maxEnd.end(), e.start) - ix.maxEnd.begin());
        const size_t b = (size_t)(std::upper_bound(tr.events.begin(), tr.events.end(), e.start, [](double v, const Event& o) { return v < o.start; }) -
                                  tr.events.begin());
        if (b <= a + 64) {
            const Event* best = nullptr;
            for (size_t j = a; j < b; ++j) {
                const Event& o = tr.events[j];
                if (o.id == e.id) continue;
                const bool first = o.start < e.start || (o.start == e.start && o.id < e.id);
                if (first && o.end() > e.start && o.end() < e.end())
                    if (!best || o.end() > best->end()) best = &o;
            }
            return best;
        }
    }
    if (!ix.fadesMade) {
        std::vector<const Event*> all;
        fadesFromAll(tr, all);
        ix.fades.assign(all.size(), -1);
        for (size_t j = 0; j < all.size(); ++j)
            if (all[j]) ix.fades[j] = (int)(all[j] - tr.events.data());
        ix.fadesMade = true;
    }
    return k < ix.fades.size() && ix.fades[k] >= 0 ? &tr.events[(size_t)ix.fades[k]] : nullptr;
}

// A marker's tag in the marker bar (a region's start tag): a little flag with its number. Markers and regions are
// numbered in the order they are kept, from 1, as the number keys find them.
QRectF TimelineWidget::Impl::markerTag(int index, const Project::Marker& m) const
{
    const QFontMetrics fm(smallFont);
    const double w = fm.horizontalAdvance(markerLabel(index, m)) + 9.0;
    return QRectF(std::floor(xAtF(m.time)), kMarkerTop + 2.0, w, kMarkerH - 4.0);
}

QString TimelineWidget::Impl::markerLabel(int index, const Project::Marker& m) const
{
    const Project& pr = app.project();
    if (m.kind == "cdtrack") {
        int n = pr.settings.cdFirstTrack;
        for (const auto& o : pr.markers)
            if (o.kind == "cdtrack" && o.id != m.id && o.time < m.time) ++n;
        return QString("Track %1").arg(n);
    }
    if (m.kind == "cdindex") {
        double trackStart = -1.0;
        for (const auto& o : pr.markers)
            if (o.kind == "cdtrack" && o.time <= m.time && o.time > trackStart) trackStart = o.time;
        int n = 2;
        for (const auto& o : pr.markers)
            if (o.kind == "cdindex" && o.id != m.id && o.time < m.time && o.time >= trackStart) ++n;
        return QString("Index %1").arg(n);
    }
    return QString::number(index + 1);
}

int TimelineWidget::Impl::markerIndex(uint64_t id) const
{
    const std::vector<Project::Marker>& ms = app.project().markers;
    for (size_t k = 0; k < ms.size(); ++k) if (ms[k].id == id) return (int)k;
    return -1;
}

void TimelineWidget::Impl::updateFonts()
{
    if (fontsMade && fontsFor == q->font()) return;
    fontsMade = true;
    fontsFor = q->font();
    rulerLabelW = 0;
    rulerShortLabelW = 0;
    titles.clear();
    fadeLabels.clear();
    ++headerGeneration;
    // VEGAS draws the track header texts (volume, pan), marker tags and the like in the window font itself, the ruler labels
    // 9 px (digit height 7 rows, digits 5 px apart) and the label above the time display 10 px (uifont.h). The font the
    // user picked in Preferences (q->font()) is kept as the base: only its size is replaced when it is the default.
    smallFont = q->font();
    rulerFont = q->font();
    labelFont = q->font();
    if (timelineFontSet <= 0) {
        smallFont = vegasUiFont(11);
        rulerFont = vegasUiFont(9);
        labelFont = vegasUiFont(10);
    } else {
        // a font chosen in Preferences: the old proportions
        if (smallFont.pixelSize() > 0) smallFont.setPixelSize(std::max(8, (int)std::lround(smallFont.pixelSize() * 0.9)));
        else if (smallFont.pointSizeF() > 0) smallFont.setPointSizeF(std::max(6.5, smallFont.pointSizeF() * 0.9));
        rulerFont = smallFont;
        for (int px = 11; px >= 7; --px) {
            rulerFont.setPixelSize(px);
            if (QFontMetrics(rulerFont).horizontalAdvance(QString("00:00:00:00")) <= 52) break;
        }
        labelFont = smallFont;
    }
    smallFm = QFontMetrics(smallFont);
}

int TimelineWidget::Impl::segmentAt(const Envelope& e, double t)
{
    int k = -1;
    for (size_t i = 0; i < e.points.size(); ++i)
        if (e.points[i].time <= t + 1e-12) k = (int)i;
    return k;
}

std::vector<TimelineWidget::Impl::EnvLane> TimelineWidget::Impl::envLanes() const
{
    std::vector<EnvLane> out;
    if (!opt.showEnvelopes) return out;
    const Project& pr = app.project();
    const QRectF lanes(lanesRect());
    auto addList = [&](const Envelopes& list, const EnvelopeOwner& owner, const QRectF& area, const QRectF& clip, double origin, double from, double to) {
        for (const Envelope& e : list) {
            if (!e.visible || e.points.empty()) continue;
            EnvLane L;
            L.ref.owner = owner;
            L.ref.kind = e.kind;
            L.ref.target = e.target;
            L.ref.param = e.param;
            L.env = &e;
            L.area = area;
            L.clip = clip.intersected(lanes);
            L.origin = origin;
            L.from = from;
            L.to = to;
            if (!L.clip.isEmpty()) out.push_back(L);
        }
    };
    for (const Row& r : rows) {
        const Track& tr = pr.tracks[(size_t)r.index];
        if (tr.envelopes.empty()) continue;
        EnvelopeOwner o;
        o.kind = EnvelopeOwner::Track;
        o.id = tr.id;
        const QRectF clip(headerW, rowTop(r), viewW(), r.h - 1);
        addList(tr.envelopes, o, envArea(clip), clip, 0.0, -1e300, 1e300);
    }
    for (const BusRow& b : busRows) {
        const Envelopes* list = AppState::envelopesOf(pr, b.owner);
        if (!list || list->empty()) continue;
        const QRectF clip(headerW, busTop(b), viewW(), b.h - 1);
        addList(*list, b.owner, envArea(clip), clip, 0.0, -1e300, 1e300);
    }
    const double vf = timeAtF(headerW - 20.0), vt = timeAtF(lanesRight() + 20.0);
    for (const Row& r : rows) {
        const Track& tr = pr.tracks[(size_t)r.index];
        const std::pair<size_t, size_t> range = eventRange((size_t)r.index, vf, vt);
        for (size_t k = range.first; k < range.second; ++k) {
            const Event& e = tr.events[k];
            if (e.envelopes.empty() || e.end() < vf || e.start > vt) continue;
            const QRectF er = eventRect(r, e);
            const double titleH = eventTitleH(er);
            const QRectF content(er.left(), er.top() + titleH, er.width(), er.height() - titleH);
            EnvelopeOwner o;
            o.kind = EnvelopeOwner::Event;
            o.id = e.id;
            addList(e.envelopes, o, envArea(content), content, e.start, e.start, e.end());
        }
    }
    std::stable_partition(out.begin(), out.end(), [&](const EnvLane& L) { return L.ref != frontEnv; });
    return out;
}

bool TimelineWidget::Impl::envLaneOf(const EnvelopeRef& ref, EnvLane* out) const
{
    for (const EnvLane& L : envLanes())
        if (L.ref == ref) { *out = L; return true; }
    return false;
}

bool TimelineWidget::Impl::hitEnvelope(const QPointF& pos, Hit& h, bool points, bool lines) const
{
    if (!opt.showEnvelopes) return false;
    const std::vector<EnvLane> lanes = envLanes();
    if (points)
        for (size_t k = lanes.size(); k-- > 0;) {
            const EnvLane& L = lanes[k];
            if (!L.clip.adjusted(-5, -5, 5, 5).contains(pos)) continue;
            int best = -1;
            double bestD = 5.5;
            for (size_t i = 0; i < L.env->points.size(); ++i) {
                if (!pointShown(L, i)) continue;
                const QPointF q = envPointPos(L, i);
                const double d = std::max(std::fabs(q.x() - pos.x()), std::fabs(q.y() - pos.y()));
                if (d < bestD) { bestD = d; best = (int)i; }
            }
            if (best >= 0) {
                h.part = Part::EnvPoint;
                h.env = L.ref;
                h.point = best;
                return true;
            }
        }
    if (lines)
        for (size_t k = lanes.size(); k-- > 0;) {
            const EnvLane& L = lanes[k];
            if (!L.clip.contains(pos)) continue;
            const double t = timeAtF(pos.x());
            if (t < L.from || t > L.to) continue;
            if (std::fabs(envY(L, envValueAt(L, t)) - pos.y()) > 4.0) continue;
            h.part = Part::EnvLine;
            h.env = L.ref;
            h.point = segmentAt(*L.env, t - L.origin);
            return true;
        }
    return false;
}

void TimelineWidget::Impl::drawEnvelope(QPainter& p, const EnvLane& L, const QRect& c)
{
    if (L.clip.intersected(QRectF(c).adjusted(-6, -6, 6, 6)).isEmpty()) return;
    // the line is computed over the whole view, not just what this paint covers, so a part painted on its own looks
    // exactly as in a whole repaint
    const QRectF clip = L.clip.intersected(QRectF(lanesRect()).adjusted(-6, -6, 6, 6));
    p.save();
    p.setClipRect(L.clip.adjusted(0, -1, 0, 1).intersected(QRectF(lanesRect())), Qt::IntersectClip);
    p.setRenderHint(QPainter::Antialiasing, true);
    const bool front = L.ref == frontEnv || hover.env == L.ref || drag.env == L.ref;
    QColor col = envelopeColor(L.ref.kind);
    if (L.ref.owner.kind == EnvelopeOwner::Track)
        if (const Track* ot = findTrackConst(L.ref.owner.id))
            if (ot->automationOff()) col = mix(col, QColor(70, 70, 70), 0.65);
    const double xa = std::max(clip.left(), xAtF(L.from)), xb = std::min(clip.right(), xAtF(L.to));
    const std::vector<EnvPoint>& pts = L.env->points;
    const double dflt = AppState::envelopeDefault(L.ref.kind);
    if (xb > xa) {
        QPolygonF line;
        size_t pi = 0;
        while (pi < pts.size() && xAtF(L.origin + pts[pi].time) < xa) ++pi;
        // sampled every 2 pixels on a grid that keeps to the timeline rather than to the view's edge, so a line moved
        // across by a scroll matches what is drawn beside it
        const double grid = xAtF(0.0);
        auto nextX = [&](double x) { return std::min(grid + 2.0 * (std::floor((x - grid) / 2.0 + 1e-9) + 1.0), xb); };
        for (double x = xa;; x = nextX(x)) {
            for (; pi < pts.size() && xAtF(L.origin + pts[pi].time) <= x; ++pi) {
                const double px = xAtF(L.origin + pts[pi].time);
                line << QPointF(px, envY(L, L.env->valueAt(pts[pi].time - 1e-9, dflt))) << QPointF(px, envY(L, pts[pi].value));
            }
            line << QPointF(x, envY(L, envValueAt(L, timeAtF(x))));
            if (x >= xb) break;
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 140), front ? 3.8 : 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
        p.setPen(QPen(front ? col.lighter(125) : col, front ? 2.0 : 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    for (size_t i = 0; i < pts.size(); ++i) {
        if (!pointShown(L, i)) continue;
        const QPointF q = envPointPos(L, i);
        if (q.x() < clip.left() - 5 || q.x() > clip.right() + 5) continue;
        const bool sel = selEnv == L.ref && selPoints.count((int)i);
        const bool hot = hover.part == Part::EnvPoint && hover.env == L.ref && hover.point == (int)i;
        const QRectF box(std::floor(q.x()) - 3.0, std::floor(q.y()) - 3.0, 7.0, 7.0);
        p.fillRect(box, QColor(10, 10, 10));
        p.fillRect(box.adjusted(1, 1, -1, -1), sel ? QColor(255, 255, 255) : (hot ? col.lighter(160) : col));
    }
    p.restore();
}

void TimelineWidget::Impl::drawEnvelopeLabel(QPainter& p)
{
    if (envLabel.isEmpty()) return;
    const QRectF box = envLabelBox();
    // a Windows tool tip as VEGAS shows it: white, a near-black line round it, the text from the left
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QColor(24, 24, 24));
    p.setBrush(QColor(255, 255, 255));
    p.drawRect(box.adjusted(0, 0, -1, -1));
    p.setFont(smallFont);
    p.setPen(QColor(0, 0, 0));
    p.drawText(box.adjusted(4, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter, envLabel);
    p.restore();
}

bool TimelineWidget::Impl::moveLabelShown() const
{
    return (drag.kind == Drag::Move || drag.kind == Drag::TrimLeft || drag.kind == Drag::TrimRight || drag.kind == Drag::StretchLeft || drag.kind == Drag::StretchRight) && drag.started && !moveLabel.isEmpty();
}

// Where the move label (the blue line from where the drag began to where it is, and the box with the amount) is drawn,
// for invalidating it as it moves.
QRect TimelineWidget::Impl::moveLabelRect() const
{
    if (!moveLabelShown()) return QRect();
    const double x0 = clampd(xAtF(moveFromT), -1e7, 1e7), x1 = clampd(xAtF(moveToT), -1e7, 1e7);   // (far zoomed in, a time is a very long way off screen)
    const double w = smallFm.horizontalAdvance(moveLabel) + 8.0;
    const double left = std::min(std::min(x0, x1), x1 >= x0 ? x1 : x1 - w), right = std::max(std::max(x0, x1), x1 >= x0 ? x1 + w : x1);
    const QRect r = QRectF(left - 2, kLoopTop - 2, right - left + 4, kLoopH + 4).toAlignedRect();
    return r.intersected(QRect(headerW, 0, viewW(), kTopH));
}

void TimelineWidget::Impl::drawMoveLabel(QPainter& p)
{
    if (!moveLabelShown()) return;
    const double x0 = xAtF(moveFromT), x1 = xAtF(moveToT);
    const double h = kLoopH, y = kLoopTop;
    p.save();
    p.setClipRect(QRect(headerW, 0, viewW(), kTopH), Qt::IntersectClip);
    p.setFont(smallFont);
    const double w = smallFm.horizontalAdvance(moveLabel) + 8.0;
    // VEGAS Pro 18 draws the line blue (beginner tutorial, 38:xx); Vegas 8 drew it grey
    p.setPen(QPen(QColor(60, 130, 230), 2.0));
    p.drawLine(QPointF(std::floor(x0) + 0.5, y + h / 2), QPointF(std::floor(x1) + 0.5, y + h / 2));
    const QRectF box(x1 >= x0 ? x1 : x1 - w, y, w, h);
    p.setPen(QColor(20, 20, 20));
    p.setBrush(QColor(255, 255, 255));
    p.drawRect(box);
    p.drawText(box, Qt::AlignCenter, moveLabel);
    p.restore();
}

Hit TimelineWidget::Impl::hitTest(const QPointF& pos) const
{
    Hit h;
    const double x = pos.x(), y = pos.y();
    if (x < 0 || y < 0 || x >= q->width() || y >= lanesBottom()) return h;
    if (y < kTopH) {
        if (x < headerW) h.part = Part::Corner;
        else if (x < lanesRight()) {
            if (y >= kRulerTop) h.part = Part::Ruler;
            else if (y >= kLoopTop) h.part = Part::LoopStrip;
            else {
                h.part = Part::MarkerBar;
                const std::vector<Project::Marker>& ms = app.project().markers;
                for (size_t k = ms.size(); k-- > 0;) {
                    if (ms[k].region && regionEndTag(ms[k]).contains(pos)) { h.part = Part::RegionEndTag; h.marker = ms[k].id; break; }
                    if (markerTag((int)k, ms[k]).contains(pos)) { h.part = Part::MarkerTag; h.marker = ms[k].id; break; }
                }
            }
        }
        return h;
    }
    if (x >= lanesRight()) return h;
    h.row = rowAtY(y);
    if (h.row >= 0) h.track = rows[(size_t)h.row].id;
    if (x >= headerW - kHeaderGap && x < headerW) {
        h.part = Part::HeaderGap;
        return h;
    }
    if (x < headerW - kHeaderGap) {
        for (size_t k = 0; k < rows.size(); ++k) {
            if (rows[k].h <= 0) continue;
            const int bottom = rowTop(rows[k]) + rows[k].h;
            if (y >= bottom - kTrackEdgePx && y < bottom + 2) {
                h.part = Part::HeaderEdge;
                h.row = (int)k;
                h.track = rows[k].id;
                return h;
            }
        }
    }
    if (h.row < 0) {
        const int gi = groupRowAtY(y);
        if (gi >= 0) {
            const GroupRow& g = groupRows[(size_t)gi];
            const Project& pr = app.project();
            h.track = g.first < pr.tracks.size() ? pr.tracks[g.first].id : 0;
            if (x >= headerW) {
                h.part = Part::Lane;
                return h;
            }
            const GroupRects gr = groupRects(g);
            const QPoint p = pos.toPoint();
            h.part = gr.mute.contains(p) ? Part::GroupMute : gr.solo.contains(p) ? Part::GroupSolo : gr.toggle.contains(p) ? Part::GroupToggle
                   : gr.name.contains(p) ? Part::GroupName : Part::GroupRow;
            return h;
        }
        const int b = busRowAtY(y);
        if (b >= 0) {
            h.bus = busRows[(size_t)b].owner;
            if (x < headerW) {
                h.part = Part::BusHeader;
                return h;
            }
            Hit eh = h;
            if (hitEnvelope(pos, eh, true, true)) return eh;
            h.part = Part::BusLane;
            return h;
        }
    }
    if (x < headerW) {
        if (h.row < 0) return h;
        const Row& r = rows[(size_t)h.row];
        const HeaderRects hr = headerRects(r);
        const QPoint p = pos.toPoint();
        h.part = Part::HeaderBody;
        if (hr.mute.contains(p)) h.part = Part::HeaderMute;
        else if (hr.solo.contains(p)) h.part = Part::HeaderSolo;
        else if (hr.fx.contains(p)) h.part = Part::HeaderFx;
        else if (r.video && hr.motion.contains(p)) h.part = Part::HeaderMotion;
        else if (!r.video && hr.arm.contains(p)) h.part = Part::HeaderArm;
        else if (!hr.autoBtn.isEmpty() && hr.autoBtn.contains(p)) h.part = Part::HeaderAuto;
        else if (!hr.phase.isEmpty() && hr.phase.contains(p)) h.part = Part::HeaderPhase;
        else if (!hr.bus.isEmpty() && hr.bus.contains(p)) h.part = Part::HeaderBus;
        else if (!hr.fxArrow.isEmpty() && hr.fxArrow.contains(p)) h.part = Part::HeaderFxArrow;
        else if (!hr.sendLabel.isEmpty() && hr.sendLabel.contains(p)) h.part = Part::HeaderSendLabel;
        else if (!hr.sendPrePost.isEmpty() && hr.sendPrePost.contains(p)) h.part = Part::HeaderSendPrePost;
        else if (!hr.send.isEmpty() && hr.send.adjusted(-7, -2, 7, 2).contains(p)) h.part = Part::HeaderSend;
        else if (!hr.compMode.isEmpty() && hr.compMode.contains(p)) h.part = Part::HeaderCompMode;
        else if (!hr.compChild.isEmpty() && hr.compChild.contains(p)) h.part = Part::HeaderCompChild;
        else if (!hr.compParent.isEmpty() && hr.compParent.contains(p)) h.part = Part::HeaderCompParent;
        else if (!hr.parentMotion.isEmpty() && hr.parentMotion.contains(p)) h.part = Part::HeaderParentMotion;
        else if (!hr.parentComp.isEmpty() && hr.parentComp.contains(p)) h.part = Part::HeaderParentComp;
        else if (!hr.meter.isEmpty() && hr.meter.adjusted(-1, -1, 1, 1).contains(p)) h.part = Part::HeaderMeter;
        else if (!hr.groupLane.isEmpty() && hr.groupLane.contains(p)) h.part = Part::HeaderGroupLane;
        else if (!hr.fade.isEmpty() && hr.fade.adjusted(-7, -2, 7, 2).contains(p)) h.part = Part::HeaderFade;
        else if (hr.menu.contains(p)) h.part = Part::HeaderMenu;
        else if (hr.name.contains(p)) h.part = Part::HeaderName;
        else if (!hr.level.isEmpty() && hr.level.adjusted(-7, -2, 7, 2).contains(p)) h.part = Part::HeaderLevel;
        else if (!hr.pan.isEmpty() && hr.pan.adjusted(-7, -2, 7, 2).contains(p)) h.part = Part::HeaderPan;
        else if (!hr.surround.isEmpty() && hr.surround.contains(p)) h.part = Part::HeaderSurround;
        return h;
    }
    h.part = Part::Lane;
    if (h.row < 0) return h;
    const Row& r = rows[(size_t)h.row];
    const Track* tr = trackOf(r);
    if (!tr) return h;
    if (hitTrackKey(pos, r, *tr, h)) return h;
    {
        Hit eh = h;
        if (hitEnvelope(pos, eh, true, false)) return eh;
    }
    // First the parts that are taken hold of: fade handles, edges, the FX button, whichever is nearest. An edge counts
    // even where another event lies over it (there would be no other way to get at it), but not with the envelope tool.
    double best = 1e9;
    uint64_t gainEvent = 0;
    for (size_t k = opt.tool == EditTool::Envelope ? 0 : tr->events.size(); k-- > 0;) {
        const Event& e = tr->events[k];
        const QRectF er = eventRect(r, e);
        if (x < er.left() - kEdgePx - 2 || x > er.right() + kEdgePx + 2 || y < er.top() || y > er.bottom()) continue;
        const bool inside = x >= er.left() && x <= er.right();
        auto consider = [&](Part part, double distance) {
            const double score = distance + (inside ? 0.0 : 0.5);
            if (score < best) { best = score; h.part = part; h.event = e.id; }
        };
        if (opt.showEventButtons) {
            if (hasMenuButton(er) && menuButtonRect(er).contains(pos)) consider(Part::EventMenu, -1.0);
            if (hasFxButton(er) && fxButtonRect(er).contains(pos)) consider(Part::EventFx, -1.0);
            if (hasCropButton(er, r.video) && cropButtonRect(er).contains(pos)) consider(Part::EventCrop, -1.0);
            if (hasGenButton(er, r.video, e) && genButtonRect(er).contains(pos)) consider(Part::EventGen, -1.0);
        }
        // The fade handles: while an event has no fade, only its small corner triangles (VEGAS's blue handles, 6 pixels
        // down and in) - on and past the event's edge the edge is taken hold of, so lengthening an event from near its
        // top doesn't start a fade instead. A fade's handle (where the fade ends, inside the event) as before.
        if (hasFadeHandles(er) && y < er.top() + kHandlePx) {
            const double fi = std::floor(xAtF(e.start + e.fadeIn)), fo = std::floor(xAtF(e.end() - e.fadeOut));
            const bool corner = y < er.top() + 6.0;
            if (e.fadeIn > 0 ? (x >= fi - 5 && x <= fi + 5) : (corner && x >= er.left() + 2.0 && x <= fi + 8))
                consider(Part::FadeIn, std::fabs(x - fi) - 0.25);
            if (e.fadeOut > 0 ? (x <= fo + 5 && x >= fo - 5) : (corner && x <= er.right() - 2.0 && x >= fo - 8))
                consider(Part::FadeOut, std::fabs(x - fo) - 0.25);
        }
        if (!gainEvent && inside && hasGainLine(er) && x > er.left() + 6.0 && x < er.right() - 6.0 && std::fabs(y - gainLineY(er, e.gain)) <= kGainGrabPx)
            gainEvent = e.id;
        if (inside && er.width() > 24.0 && y > er.bottom() - 8.0 && e.length > 0) {
            const double fx = std::floor(xAtF(e.start + clampd(e.snapOffset, 0.0, e.length)));
            if (x >= fx - 1.0 && x <= fx + 7.0) consider(Part::EventSnap, -0.5);
        }
        const double inner = std::min(kEdgePx, er.width() / 3.0);
        if (x >= er.left() - kEdgePx && x <= er.left() + inner) consider(Part::EventLeft, std::fabs(x - er.left()));
        if (x <= er.right() + kEdgePx && x >= er.right() - inner) consider(Part::EventRight, std::fabs(x - er.right()));
    }
    if (h.event) return h;
    {
        Hit eh = h;
        if (hitEnvelope(pos, eh, false, true)) return eh;
    }
    if (gainEvent) {
        h.part = Part::EventGain;
        h.event = gainEvent;
        return h;
    }
    for (size_t k = tr->events.size(); k-- > 0;) {
        const Event& e = tr->events[k];
        if (eventRect(r, e).contains(pos)) {
            h.part = Part::EventBody;
            h.event = e.id;
            return h;
        }
    }
    return h;
}

// The times that things snap to: zero, the cursor, the ends of the loop region, the edges of every event not being
// dragged, the markers and region ends (Snap to Markers) and the ruler's numbered marks in view (Snap to Grid).
std::vector<double> TimelineWidget::Impl::snapTargets(const std::set<uint64_t>& moving, bool withCursor, uint64_t movingMarker) const
{
    std::vector<double> v;
    v.push_back(0.0);
    if (withCursor) v.push_back(app.cursor());
    if (app.loopEnd > app.loopStart) {
        v.push_back(app.loopStart);
        v.push_back(app.loopEnd);
    }
    std::set<uint64_t> own;
    if (!opt.snapToAllEvents) {
        for (const Track& t : app.project().tracks)
            for (const Event& e : t.events)
                if (moving.count(e.id)) own.insert(t.id);
        if (own.empty()) own.insert(app.currentTrack);
    }
    for (const Track& t : app.project().tracks)
        for (const Event& e : t.events)
            if (!moving.count(e.id) && (opt.snapToAllEvents || own.count(t.id))) {
                v.push_back(e.start);
                v.push_back(e.end());
            }
    if (opt.snapToMarkers)
        for (const auto& m : app.project().markers)
            if (m.id != movingMarker) {
                v.push_back(m.time);
                if (m.region) v.push_back(m.time + m.length);
            }
    // the media markers on the events (Beat Detection's, saved from the Trimmer, the file's own) are snap objects too
    // while shown (View > Event Media Markers)
    if (opt.snapToMarkers && opt.showMediaMarkers)
        for (const Track& t : app.project().tracks)
            for (const Event& e : t.events) {
                if (moving.count(e.id) || e.rate <= 0) continue;
                const MediaItem* m = mediaOf(e.mediaId);
                if (!m) continue;
                auto add = [&](double mediaTime) {
                    const double at = e.start + (mediaTime - e.offset) / e.rate;
                    if (at >= e.start && at <= e.end()) v.push_back(at);
                };
                for (const auto& mk : m->info.markers) add(mk.first);
                for (const MediaItem::Marker& mk : m->markers) add(mk.time);
            }
    if (opt.snapToGrid) {
        const double step = gridStep(2.0);
        const double from = std::max(0.0, viewStart - viewW() / pps), to = viewStart + 2.0 * viewW() / pps;
        for (int64_t k = (int64_t)std::floor(from / step); (double)k * step <= to; ++k) v.push_back((double)k * step);
    }
    std::sort(v.begin(), v.end());
    return v;
}

// The grid's spacing in seconds (Options > Grid Spacing), at least 'minPx' pixels apart at this zoom (a fine grid zoomed
// out goes by whole multiples of itself so it is never drawn as a grey wash).
double TimelineWidget::Impl::gridStep(double minPx) const
{
    const double f = fps();
    if (opt.gridSpacing == "ruler" || opt.gridSpacing.empty()) return (double)rulerStepNow(pps) / f;
    const ProjectSettings& s = app.project().settings;
    const double beat = 60.0 / (s.tempo > 0 ? s.tempo : 120.0);
    const std::string& g = opt.gridSpacing;
    double step = g == "minutes" ? 60.0 : g == "seconds" ? 1.0 : g == "milliseconds" ? 0.001 : g == "frames" ? 1.0 / f
                : g == "measures" ? beat * std::max(1, s.beatsPerMeasure) : g == "quarter" ? beat : g == "quarter3" ? beat * 2.0 / 3.0
                : g == "8th" ? beat / 2.0 : g == "8th3" ? beat / 3.0 : g == "16th" ? beat / 4.0 : g == "16th3" ? beat / 6.0
                : g == "32nd" ? beat / 8.0 : g == "32nd3" ? beat / 12.0 : 0.0;
    if (!(step > 0)) return (double)rulerStepNow(pps) / f;
    const double base = step;
    for (int k = 2; step * pps < minPx && k < 1000000; k = k < 10 ? k + (k < 5 ? 3 : 5) : k * 10) step = base * k;
    return step;
}

double TimelineWidget::Impl::quantized(double t) const
{
    if (!opt.quantize) return t;
    if (app.prefs.noQuantizeAudioOnly && drag.kind != Drag::None && dragIsAudioOnly()) return t;
    return app.project().quantize(t);
}

bool TimelineWidget::Impl::dragIsAudioOnly() const
{
    if (drag.audioOnly < 0) {
        drag.audioOnly = drag.movers.empty() ? 0 : 1;
        const Project& p = app.project();
        for (const Mover& m : drag.movers)
            if (m.track >= 0 && m.track < (int)p.tracks.size() && p.tracks[(size_t)m.track].type != TrackType::Audio) drag.audioOnly = 0;
    }
    return drag.audioOnly == 1;
}

double TimelineWidget::Impl::snapReach() const { return std::max(1, std::min(64, vprefs::number("prefs/snapDistance"))) / pps; }

bool TimelineWidget::Impl::nearest(const std::vector<double>& targets, double t, double* out, double reach) const
{
    auto it = std::lower_bound(targets.begin(), targets.end(), t);
    bool found = false;
    double best = reach;
    if (it != targets.end() && *it - t <= best) { best = *it - t; *out = *it; found = true; }
    if (it != targets.begin() && t - *(it - 1) <= best) { *out = *(it - 1); found = true; }
    return found;
}

double TimelineWidget::Impl::snapped(const std::vector<double>& targets, double t, Qt::KeyboardModifiers mods, double* line) const
{
    *line = -1;
    double target = 0;
    if (snapOn(mods) && nearest(targets, t, &target)) {
        t = target;
        *line = target;
    }
    return std::max(0.0, quantized(t));
}

}  // namespace app
}  // namespace reno
