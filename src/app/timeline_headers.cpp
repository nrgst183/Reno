// Track headers, button icons and the ruler, cursor and time display of the timeline.
#include "timeline_internal.h"

namespace reno {
namespace app {

void TimelineWidget::Impl::drawFxIcon(QPainter& p, const QRectF& b, const QColor& color, bool bold) const
{
    QFont f = p.font();
    f.setFamily("serif");
    f.setPixelSize(std::max(8, (int)std::lround(b.height() * 0.86)));
    f.setItalic(true);
    f.setBold(bold);
    p.setFont(f);
    p.setPen(color);
    drawKeptText(p, b.adjusted(0, -1, 0, -1), QStringLiteral("fx"), fxSigns[bold ? 1 : 0], true);
}

void TimelineWidget::Impl::drawCropIcon(QPainter& p, const QRectF& b, const QColor& color)
{
    const QPointF c = b.center();
    const double s = std::min(b.width(), b.height()) * 0.3;
    p.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::SquareCap));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(QPolygonF() << QPointF(c.x() - s - 2.0, c.y() - s) << QPointF(c.x() + s, c.y() - s) << QPointF(c.x() + s, c.y() + s + 2.0));
    p.drawPolyline(QPolygonF() << QPointF(c.x() - s, c.y() - s - 2.0) << QPointF(c.x() - s, c.y() + s) << QPointF(c.x() + s + 2.0, c.y() + s));
}

// The Generated Media button's picture, drawn after VEGAS's: a light blue film frame (sprocket holes along its top and
// bottom, a picture inside) with a white page of text over its lower right corner, all outlined in dark. Laid out on a
// 16 x 16 grid, scaled to the button.
void TimelineWidget::Impl::drawGenIcon(QPainter& p, const QRectF& b)
{
    const QColor ink(35, 35, 35), blue(108, 189, 223), paper(240, 240, 240);
    const double u = std::min(b.width(), b.height()) / 16.0;
    const QPointF o(b.left() + (b.width() - 16.0 * u) / 2.0, b.top() + (b.height() - 16.0 * u) / 2.0);
    auto box = [&](double x, double y, double w, double h, const QColor& c) { p.fillRect(QRectF(o.x() + x * u, o.y() + y * u, w * u, h * u), c); };
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    // the frame
    box(0, 1, 15, 14, ink);
    box(1, 2, 13, 12, blue);
    for (int k = 0; k < 5; ++k) box(3 + 2 * k, 3, 1, 1, ink);
    for (int k = 0; k < 3; ++k) box(3 + 2 * k, 12, 1, 1, ink);
    // the picture in it
    box(2, 5, 11, 1, ink);
    box(2, 5, 1, 6, ink);
    box(12, 5, 1, 2, ink);
    box(2, 10, 6, 1, ink);
    // the page
    box(8, 7, 8, 9, ink);
    box(9, 8, 6, 7, paper);
    box(10, 10, 4, 1, ink);
    box(10, 12, 3, 1, ink);
    p.restore();
}

// A round track header button, colored as VEGAS colors them (mute pink, solo gold, the others grey), brighter and ringed
// while on.
void TimelineWidget::Impl::drawHeaderButton(QPainter& p, const QRect& r, Icon icon, bool on, bool hot, const QColor& mark) const
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF b = QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor fill;
    switch (icon) {
    case Icon::Mute: fill = on ? QColor(240, 70, 84) : QColor(224, 138, 150); break;
    case Icon::Solo: fill = on ? QColor(255, 206, 40) : QColor(186, 160, 86); break;
    case Icon::Arm: fill = on ? QColor(236, 60, 60) : QColor(150, 150, 150); break;
    default: fill = on ? QColor(150, 196, 150) : QColor(150, 150, 150); break;
    }
    if (hot) fill = fill.lighter(118);
    p.setPen(QPen(on ? QColor(255, 255, 255) : QColor(30, 30, 30), on ? 1.4 : 1.0));
    p.setBrush(fill);
    p.drawEllipse(b);
    const QColor ink(34, 30, 30);
    const QPointF c = b.center();
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize((int)std::lround(b.height() * 0.62));
    p.setFont(f);
    switch (icon) {
    case Icon::Mute:
        p.setPen(ink);
        p.drawText(b.adjusted(0, 0, -1, 0), Qt::AlignCenter, "M");
        {
            const QPointF n(b.right() - 2.8, b.top() + 3.2);
            p.setPen(QPen(QColor(255, 255, 255), 1.1));
            p.setBrush(QColor(28, 28, 28));
            p.drawEllipse(n, 3.4, 3.4);
            p.drawLine(QPointF(n.x() - 1.9, n.y() + 1.9), QPointF(n.x() + 1.9, n.y() - 1.9));
        }
        break;
    case Icon::Solo:
        p.setPen(ink);
        p.drawText(b.adjusted(-1, 0, -2, 0), Qt::AlignCenter, "S");
        p.setPen(QPen(QColor(28, 28, 28), 1.0));
        p.setBrush(QColor(255, 255, 255));
        p.setRenderHint(QPainter::Antialiasing, false);
        p.drawRect(QRectF(b.right() - 2.5, b.top() - 1.0, 2.5, 7.0));
        p.drawRect(QRectF(b.right() - 2.5, b.top() + 7.5, 2.5, 2.5));
        p.setRenderHint(QPainter::Antialiasing, true);
        break;
    case Icon::Fx:
        drawFxIcon(p, b, mark, on);
        break;
    case Icon::Arm:
        p.setPen(Qt::NoPen);
        p.setBrush(on ? QColor(255, 255, 255) : QColor(200, 40, 40));
        p.drawEllipse(c, 3.6, 3.6);
        break;
    case Icon::Motion:
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(mark, 1.1));
        p.drawRect(QRectF(c.x() - 4.5, c.y() - 3.5, 9, 7));
        p.setBrush(mark);
        p.setPen(Qt::NoPen);
        p.drawRect(QRectF(c.x() - 0.5, c.y() - 2.5, 4, 3.5));
        break;
    }
    p.restore();
}

// A slider in a track header: a thin groove with VEGAS's square knob (for pan, a pointer above the groove). 'travel' is
// where the knob's middle goes (the groove reaches half a knob further each way); 's' is its place (0..1).
void TimelineWidget::Impl::drawSlider(QPainter& p, const QRect& travel, double s, bool pointer, bool hot, bool onLight)
{
    const QRect r = travel.adjusted(-6, 0, 6, 0);
    const int cy = r.center().y();
    const double x = travel.left() + clampd(s, 0.0, 1.0) * travel.width();
    p.save();
    if (pointer) {
        p.fillRect(QRect(r.left(), cy + 3, r.width(), 3), QColor(38, 38, 38));
        p.setRenderHint(QPainter::Antialiasing, true);
        QPolygonF tri;
        tri << QPointF(x - 6.5, cy - 4) << QPointF(x + 6.5, cy - 4) << QPointF(x, cy + 3);
        p.setPen(QPen(QColor(24, 24, 24), 1.0));
        p.setBrush(hot ? QColor(255, 255, 255) : QColor(236, 236, 236));
        p.drawPolygon(tri);
    } else {
        p.fillRect(QRectF(r.left(), cy - 1, x - r.left(), 2), onLight ? QColor(212, 212, 212) : QColor(132, 132, 132));
        p.fillRect(QRectF(r.left(), cy + 1, x - r.left(), 1), QColor(60, 60, 60));
        p.fillRect(QRectF(x, cy - 1, r.right() + 1 - x, 3), QColor(38, 38, 38));
        const QRectF k(std::floor(x) - 6.0, cy - 5.0, 12.0, 11.0);
        p.fillRect(k, QColor(24, 24, 24));
        p.fillRect(k.adjusted(1, 1, -1, -1), hot ? QColor(255, 255, 255) : QColor(240, 240, 240));
        p.fillRect(QRectF(k.left() + 3.0, k.top() + 3.0, 2.0, 5.0), QColor(24, 24, 24));
        p.fillRect(QRectF(k.right() - 5.0, k.top() + 3.0, 2.0, 5.0), QColor(24, 24, 24));
    }
    p.restore();
}

void TimelineWidget::Impl::drawKindIcon(QPainter& p, const QPointF& at, bool video)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (video) {
        const QRectF f(at.x(), at.y(), 9.0, 10.0);
        p.setPen(QPen(QColor(20, 20, 20), 1.0));
        p.setBrush(QColor(240, 240, 240));
        p.drawRect(f);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 20, 20));
        for (int k = 0; k < 3; ++k) {
            p.drawRect(QRectF(f.left() + 1.0, f.top() + 1.5 + k * 3.0, 1.2, 1.5));
            p.drawRect(QRectF(f.right() - 2.2, f.top() + 1.5 + k * 3.0, 1.2, 1.5));
        }
    } else {
        QPolygonF s;
        s << QPointF(at.x() + 7.5, at.y()) << QPointF(at.x() + 7.5, at.y() + 11.0) << QPointF(at.x() + 2.5, at.y() + 7.0)
          << QPointF(at.x(), at.y() + 7.0) << QPointF(at.x(), at.y() + 4.0) << QPointF(at.x() + 2.5, at.y() + 4.0);
        p.setPen(QPen(QColor(20, 20, 20), 1.0));
        p.setBrush(QColor(240, 240, 240));
        p.drawPolygon(s);
    }
    p.restore();
}

void TimelineWidget::Impl::drawTextButton(QPainter& p, const QRect& r, const QString& text, bool on, const QColor& onColor, bool hot, bool darkText)
{
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(hot ? QColor(200, 200, 204) : QColor(22, 22, 24), 1.0));
    p.setBrush(on ? onColor : QColor(70, 70, 75));
    p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), 3.0, 3.0);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(on ? (darkText ? QColor(30, 26, 10) : QColor(255, 255, 255)) : QColor(206, 206, 210));
    p.drawText(r, Qt::AlignCenter, text);
}

void TimelineWidget::Impl::drawAutoKnob(QPainter& p, const QRect& travel, double s)
{
    const double x = travel.left() + clampd(s, 0.0, 1.0) * travel.width();
    const QPointF c(x, travel.center().y() + 0.5);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(18, 18, 20), 3.0));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, 5.5, 5.5);
    p.setPen(QPen(QColor(255, 176, 60), 1.6));
    p.drawEllipse(c, 5.5, 5.5);
    p.restore();
}

void TimelineWidget::Impl::drawAutoIcon(QPainter& p, const QRect& r, bool on, const std::string& mode)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor ink = on ? QColor(255, 255, 255) : QColor(40, 40, 40);
    const QRectF b = QRectF(r).adjusted(4.0, 3.0, -4.0, -3.0);
    for (int k = 0; k < 3; ++k) {
        const double x = b.left() + b.width() * (0.18 + 0.32 * k);
        p.setPen(QPen(ink, 1.0));
        p.drawLine(QPointF(x, b.top()), QPointF(x, b.bottom()));
        const double y = b.top() + b.height() * (k == 0 ? 0.65 : k == 1 ? 0.3 : 0.5);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawRect(QRectF(x - 1.6, y - 1.2, 3.2, 2.4));
    }
    if (on) {
        const char* letter = mode == "off" ? "O" : mode == "touch" ? "T" : mode == "latch" ? "L" : "R";
        QFont f = p.font();
        f.setPixelSize(7);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(255, 176, 60));
        p.drawText(QRectF(r).adjusted(0, 0, -1, 1), Qt::AlignRight | Qt::AlignBottom, letter);
    }
    p.restore();
}

void TimelineWidget::Impl::drawAutoArrow(QPainter& p, const QRect& r)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QPolygonF tri;
    const double x = r.right() - 3.0, y = r.top() + 3.0;
    tri << QPointF(x - 2.5, y) << QPointF(x + 2.5, y) << QPointF(x, y + 3.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(30, 30, 30));
    p.drawPolygon(tri);
    p.restore();
}

QString TimelineWidget::Impl::busLabel(const Track& t) const
{
    if (!t.output) return "Master";
    for (const reno::Bus& b : app.project().buses)
        if (b.id == t.output) return QString::fromStdString(b.name.empty() ? std::string("Bus") : b.name);
    return "Master";
}

// A header slider: 's' is the knob's place (0..1), 'from' where the blue part starts, 'mark' a tick at the normal
// setting (-1: none).
void TimelineWidget::Impl::drawSmallSurround(QPainter& p, const QRect& r, const SurroundPan& sp, bool hot) const
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF box = QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(hot ? QColor(220, 220, 224) : QColor(20, 20, 20), 1.0));
    p.setBrush(QColor(46, 46, 46));
    p.drawRect(box);
    const QRectF room = box.adjusted(3.0, 3.0, -3.0, -3.0);
    const QPointF mid = room.center();
    const QColor line = QColor(84, 84, 84);
    p.setPen(QPen(line, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(room);
    p.drawLine(QPointF(room.left(), mid.y()), QPointF(room.right(), mid.y()));
    p.drawLine(QPointF(mid.x(), room.top()), QPointF(mid.x(), room.bottom()));
    auto at = [&](double x, double y) { return QPointF(mid.x() + x * room.width() * 0.5, mid.y() - y * room.height() * 0.5); };
    const struct { int ch; double x, y; } spk[5] = {{ChL, -1, 1}, {ChR, 1, 1}, {ChC, 0, 1}, {ChLs, -1, -1}, {ChRs, 1, -1}};
    const bool fixed = sp.route != "surround";
    for (const auto& k : spk) {
        bool lit = false;
        if (fixed)
            lit = (sp.route == "front" && (k.ch == ChL || k.ch == ChR)) || (sp.route == "center" && k.ch == ChC) ||
                  (sp.route == "rear" && (k.ch == ChLs || k.ch == ChRs));
        const bool muted = (sp.speakerMutes & (1u << k.ch)) != 0;
        p.setPen(Qt::NoPen);
        p.setBrush(muted ? QColor(200, 60, 50) : lit ? QColor(240, 240, 240) : QColor(150, 150, 150));
        const double d = r.width() >= 30 ? 2.5 : 2.0;
        p.drawRect(QRectF(at(k.x, k.y) - QPointF(d, d), QSizeF(2 * d, 2 * d)));
    }
    if (fixed && sp.route == "lfe") {
        p.setPen(QColor(240, 240, 240));
        QFont f = smallFont;
        f.setPixelSize(std::max(7, std::min(10, r.width() / 4)));
        p.setFont(f);
        p.drawText(room, Qt::AlignCenter, "LFE");
    }
    if (!fixed) {
        double x = 0, y = 0, c = 1;
        surroundPointAt(sp, app.cursor(), x, y, c);
        const QPointF pt = at(clampd(x, -1, 1), clampd(y, -1, 1));
        p.setPen(QPen(QColor(0, 0, 0), 1.0));
        p.setBrush(QColor(255, 255, 255));
        const double rad = r.width() >= 30 ? 3.5 : 2.5;
        p.drawEllipse(pt, rad, rad);
    }
    p.restore();
}

// The time selection's length as the box on the time selection bar writes it: seconds and frames ("30.04"), with minutes
// (and hours) before them when long.
QString TimelineWidget::Impl::selectionLengthText(double length) const
{
    const int rate = std::max(1, (int)std::lround(fps()));
    const int64_t frames = (int64_t)std::llround(std::max(0.0, length) * rate);
    const int64_t secs = frames / rate, ff = frames % rate;
    const int digits = frameDigits(rate);
    const QString fr = QString("%1").arg((qlonglong)ff, digits, 10, QChar('0'));
    if (secs >= 3600) return QString("%1:%2:%3.%4").arg((qlonglong)(secs / 3600)).arg((qlonglong)(secs / 60 % 60), 2, 10, QChar('0')).arg((qlonglong)(secs % 60), 2, 10, QChar('0')).arg(fr);
    if (secs >= 60) return QString("%1:%2.%3").arg((qlonglong)(secs / 60)).arg((qlonglong)(secs % 60), 2, 10, QChar('0')).arg(fr);
    return QString("%1.%2").arg((qlonglong)secs).arg(fr);
}

// The time display's text is sized by its form, not its digits (every digit counted as an 8, as wide as any in a font
// with digits of different widths), so the size doesn't change from one frame to the next.
QString TimelineWidget::Impl::sizingText(QString text)
{
    for (QChar& c : text)
        if (c.isDigit()) c = QChar('8');
    return text;
}

static QString elidedFormatName(const QFont& font, const QString& title, int width)
{
    static QFont lastFont;
    static QString lastTitle, lastOut;
    static int lastWidth = -1;
    if (lastWidth == width && lastTitle == title && lastFont == font) return lastOut;
    lastOut = QFontMetrics(font).elidedText(title, Qt::ElideRight, width);
    lastFont = font; lastTitle = title; lastWidth = width;
    return lastOut;
}

// The pixel size the big time display is drawn at: the biggest from 'top' down to 10 at which the form of the text
// (every digit an 8) fits 'width'. The time changes every tick but its form and the room don't, so the last answer is
// kept (trying size after size makes a font of each, which costs more than drawing the text).
static int fittingPixelSize(const QFont& base, bool bold, const QString& sizing, int width, int top)
{
    static QFont lastFont;
    static bool lastBold = false, have = false;
    static QString lastSizing;
    static int lastWidth = 0, lastTop = 0, lastPx = 0;
    if (have && lastBold == bold && lastWidth == width && lastTop == top && lastSizing == sizing && lastFont == base) return lastPx;
    QFont f = base;
    if (bold) f.setBold(true);
    int px = top;
    for (; px > 9; --px) {
        f.setPixelSize(px);
        if (QFontMetrics(f).horizontalAdvance(sizing) <= width) break;
    }
    lastPx = px > 9 ? px : 10;
    lastFont = base; lastBold = bold; lastSizing = sizing; lastWidth = width; lastTop = top; have = true;
    return lastPx;
}

// The grouping lane down the left of a track group's headers (VEGAS 18's is this khaki)
static const QColor kGroupLane(124, 120, 80);

// The small round buttons of VEGAS 18's compositing controls: Compositing Mode (and a parent's Parent Composite Mode),
// two overlapping rings; Make Compositing Child, a ring with a smaller one tucked in at its bottom right; Make
// Compositing Parent, the same at its top left. Greyed out where the command does not apply.
enum class CompIcon { Mode, Child, Parent };
static void drawCompButton(QPainter& p, const QRect& r, CompIcon icon, bool on, bool enabled, bool hot)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!enabled) p.setOpacity(0.35);
    const QRectF b = QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor fill = on ? QColor(150, 196, 150) : QColor(150, 150, 150);
    if (hot && enabled) fill = fill.lighter(118);
    p.setPen(QPen(on ? QColor(255, 255, 255) : QColor(30, 30, 30), on ? 1.4 : 1.0));
    p.setBrush(fill);
    p.drawEllipse(b);
    const QPointF c = b.center();
    const QColor ink(28, 28, 28);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink, 1.2));
    switch (icon) {
    case CompIcon::Mode:
        p.drawEllipse(QPointF(c.x() - 1.8, c.y()), 3.2, 3.2);
        p.drawEllipse(QPointF(c.x() + 1.8, c.y()), 3.2, 3.2);
        break;
    case CompIcon::Child:
    case CompIcon::Parent: {
        const double d = icon == CompIcon::Child ? 1.0 : -1.0;
        p.drawEllipse(QPointF(c.x() - d * 1.2, c.y() - d * 1.2), 3.6, 3.6);
        p.setBrush(ink);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(c.x() + d * 2.6, c.y() + d * 2.6), 2.0, 2.0);
        break;
    }
    }
    p.restore();
}

// The little "group" mark on a track group header's Mute / Solo button: three short lines at its bottom left.
static void drawGroupMark(QPainter& p, const QRect& r)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(QRect(r.left() - 1, r.bottom() - 6, 6, 7), QColor(28, 28, 28));
    for (int k = 0; k < 3; ++k) p.fillRect(QRect(r.left(), r.bottom() - 5 + k * 2, 4, 1), QColor(235, 235, 235));
    p.restore();
}

// A track's output meter (VEGAS 18's in the audio track header): two bars, left and right, lit from silence (meterLo)
// to the level, green, yellow over -9 dB and red over -3 dB; the held peak as a line; its value as a number (on red
// once the sound has clipped); a dB scale over the dark part. Vertical: the number above the bars; across: at the
// right. 'm' null: the meter as it is with no sound.
void TimelineWidget::Impl::drawMeter(QPainter& p, const QRect& r, bool vertical, const TrackMeter* m) const
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    const int readout = vertical ? 10 : 26;
    const QRect bars = vertical ? r.adjusted(0, readout, 0, 0) : r.adjusted(0, 0, -readout, 0);
    const QRect num = vertical ? QRect(r.left() - 3, r.top(), r.width() + 6, readout - 1) : QRect(bars.right() + 3, r.top() - 1, readout - 3, r.height() + 2);
    p.fillRect(bars, QColor(18, 18, 18));
    const int len = vertical ? bars.height() - 2 : bars.width() - 2;
    if (len <= 2) {
        p.restore();
        return;
    }
    auto frac = [&](double db) { return clampd((db - meterLo) / -meterLo, 0.0, 1.0); };
    auto dbOf = [](float v) { return v > 1e-6f ? 20.0 * std::log10((double)v) : -200.0; };
    const int thick = std::max(1, ((vertical ? bars.width() : bars.height()) - 3) / 2);
    for (int c = 0; c < 2; ++c) {
        // a bar's part from 'a' to 'b' (fractions of the length) in a color
        auto part = [&](double a, double b, const QColor& col) {
            if (b <= a) return;
            const int pa = (int)std::lround(a * len), pb = (int)std::lround(b * len);
            if (pb <= pa) return;
            if (vertical) p.fillRect(QRect(bars.left() + 1 + c * (thick + 1), bars.bottom() - pb, thick, pb - pa), col);
            else p.fillRect(QRect(bars.left() + 1 + pa, bars.top() + 1 + c * (thick + 1), pb - pa, thick), col);
        };
        const double lv = m ? frac(dbOf(m->level[c])) : 0.0;
        const double y9 = frac(-9.0), y3 = frac(-3.0);
        part(0.0, std::min(lv, y9), QColor(40, 205, 60));
        part(y9, std::min(lv, y3), QColor(230, 210, 40));
        part(y3, lv, QColor(235, 55, 40));
        if (m && m->hold[c] > 1e-6f) {
            const double hv = frac(dbOf(m->hold[c]));
            const QColor hc = hv >= y3 ? QColor(255, 90, 70) : QColor(230, 230, 230);
            part(std::max(0.0, hv - 1.0 / len), hv, hc);
        }
    }
    // the scale: a mark every 6 dB (3 where the meter is long enough), numbered where there is room
    {
        QFont f = smallFont;
        f.setPixelSize(vertical ? 7 : 8);
        p.setFont(f);
        const QFontMetrics fm(f);
        const double stepPx = len * 6.0 / -meterLo;
        const int step = stepPx >= (vertical ? 18 : 30) ? 3 : stepPx >= (vertical ? 9 : 15) ? 6 : 12;
        int lastEdge = -1000;
        for (int db = step; db < (int)-meterLo; db += step) {
            const int at = (int)std::lround(frac(-db) * len);
            const QString t = QString::number(db);
            p.setPen(QColor(150, 150, 150));
            if (vertical) {
                const int y = bars.bottom() - at;
                if (std::abs(y - lastEdge) < fm.height() - 2) continue;
                lastEdge = y;
                p.drawText(QRect(bars.left(), y - fm.height() / 2, bars.width(), fm.height()), Qt::AlignRight | Qt::AlignVCenter, t);
            } else {
                const int x = bars.left() + 1 + at;
                const int w = fm.horizontalAdvance(t);
                if (x - w / 2 < lastEdge + 3 || x - w / 2 < bars.left() || x + w / 2 > bars.right()) continue;
                lastEdge = x + w / 2;
                p.drawText(QRect(x - w / 2 - 1, bars.top(), w + 2, bars.height()), Qt::AlignCenter, t);
            }
        }
    }
    // the held peak's value
    if (m && std::max(m->hold[0], m->hold[1]) > 1e-6f) {
        const double db = dbOf(std::max(m->hold[0], m->hold[1]));
        QFont f = smallFont;
        f.setPixelSize(vertical ? 8 : 9);
        p.setFont(f);
        if (m->clip) p.fillRect(num, QColor(200, 30, 30));
        p.setPen(m->clip ? QColor(255, 255, 255) : kText);
        p.drawText(num, (vertical ? Qt::AlignHCenter : Qt::AlignRight) | Qt::AlignVCenter, QString::number(db, 'f', 1));
    }
    p.restore();
}

// The rows of track groups (VEGAS 18 manual p214): in the track list, the Collapse/Expand triangle over the grouping
// lane, the name, Mute and Solo Track Group; in the timeline ('lanes'), an empty strip, or for a collapsed group dark
// gray bars where its tracks' events are.
void TimelineWidget::Impl::paintGroupRows(QPainter& p, const QRect& clip, bool lanes)
{
    if (groupRows.empty()) return;
    const Project& pr = app.project();
    const QRect area = lanes ? lanesRect() : headerColumn();
    const QRect c = area.intersected(clip);
    if (c.isEmpty()) return;
    p.save();
    p.setClipRect(c);
    for (const GroupRow& g : groupRows) {
        const int y = groupTop(g);
        if (y > c.bottom() || y + g.h < c.top()) continue;
        const bool collapsed = collapsedGroups.count(g.group) != 0;
        if (lanes) {
            p.fillRect(QRect(c.left(), y, c.width(), g.h - 1), QColor(40, 40, 42));
            p.fillRect(QRect(c.left(), y + g.h - 1, c.width(), 1), kLine);
            if (!collapsed) continue;
            const double from = timeAtF(c.left() - 2.0), to = timeAtF(c.right() + 2.0);
            for (size_t k = g.first; k <= g.last && k < pr.tracks.size(); ++k) {
                const std::pair<size_t, size_t> range = eventRange(k, from, to);
                const auto& ev = pr.tracks[k].events;
                for (size_t e = range.first; e < range.second; ++e) {
                    if (ev[e].end() < from || ev[e].start > to) continue;
                    const double x0 = std::floor(xAtF(ev[e].start)), x1 = std::floor(xAtF(ev[e].end()));
                    p.fillRect(QRectF(x0, y + 4, std::max(1.0, x1 - x0), g.h - 9), QColor(78, 78, 80));
                }
            }
            continue;
        }
        const GroupRects r = groupRects(g);
        const bool hot = hover.track && (hover.part == Part::GroupRow || hover.part == Part::GroupToggle || hover.part == Part::GroupName ||
                                         hover.part == Part::GroupMute || hover.part == Part::GroupSolo) &&
                         g.first < pr.tracks.size() && pr.tracks[g.first].id == hover.track;
        p.fillRect(QRect(0, y, headerW - kHeaderGap, g.h), QColor(52, 52, 54));
        p.fillRect(QRect(0, y + g.h - 1, headerW - kHeaderGap, 1), kLine);
        // the triangle: down while expanded, right while collapsed
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(hot && hover.part == Part::GroupToggle ? QColor(255, 255, 255) : QColor(225, 225, 225));
        const QPointF tc = QRectF(r.toggle).center();
        QPolygonF tri;
        if (collapsed) tri << QPointF(tc.x() - 2.5, tc.y() - 4.0) << QPointF(tc.x() - 2.5, tc.y() + 4.0) << QPointF(tc.x() + 2.5, tc.y());
        else tri << QPointF(tc.x() - 4.0, tc.y() - 2.0) << QPointF(tc.x() + 4.0, tc.y() - 2.0) << QPointF(tc.x(), tc.y() + 3.0);
        p.drawPolygon(tri);
        p.restore();
        // its scribble strip: the name typed there (VEGAS 18 manual p214: "Surfing"), none until then
        p.setFont(q->font());
        p.setPen(QColor(226, 214, 150));
        if (!(naming == Naming::Group && renaming == g.group))
            p.drawText(r.name, Qt::AlignVCenter | Qt::AlignLeft,
                       QFontMetrics(q->font()).elidedText(QString::fromStdString(pr.trackGroupName(g.group)), Qt::ElideRight, r.name.width()));
        bool allMuted = true, allSolo = true;
        for (size_t k = g.first; k <= g.last && k < pr.tracks.size(); ++k) {
            allMuted = allMuted && pr.tracks[k].mute;
            allSolo = allSolo && pr.tracks[k].solo;
        }
        drawHeaderButton(p, r.mute, Icon::Mute, allMuted, hot && hover.part == Part::GroupMute, QColor());
        drawGroupMark(p, r.mute);
        drawHeaderButton(p, r.solo, Icon::Solo, allSolo, hot && hover.part == Part::GroupSolo, QColor());
        drawGroupMark(p, r.solo);
    }
    p.restore();
}

void TimelineWidget::Impl::paintHeaders(QPainter& p, const QRect& clip)
{
    const QRect c = QRect(0, kTopH, headerW, std::max(0, lanesBottom() - kTopH)).intersected(clip);
    if (c.isEmpty()) return;
    p.save();
    p.setClipRect(c);
    p.fillRect(c, kBelowBg);
    const Project& pr = app.project();
    const QFontMetrics nameMetrics(q->font());
    QFont number = q->font();
    number.setBold(true);
    number.setPixelSize(13);
    for (const Row& r : rows) {
        const HeaderRects h = headerRects(r);
        if (!h.all.intersects(c)) continue;
        drawHeaderCached(p, r, h.all, kBelowBg, [&](QPainter& p) {
        const Track& tr = pr.tracks[(size_t)r.index];
        const bool current = r.id == app.currentTrack || selTracks.count(r.id);
        const bool hot = hover.onHeader() && hover.track == r.id;
        const QColor tc = trackColor(tr, r.index);
        p.fillRect(h.body, current ? kHeaderCurrent : kHeaderBg);
        p.fillRect(h.strip, tc);
        // the grouping lane; a compositing child's parents' colors down its left, its header nested in theirs
        if (!h.groupLane.isEmpty()) p.fillRect(h.groupLane, kGroupLane);
        if (r.video && h.indent > (h.groupLane.isEmpty() ? 0 : kGroupLaneW)) {
            std::vector<const Track*> parents;
            compositeDepth(tr, &parents);
            int x = kHeaderMargin + (h.groupLane.isEmpty() ? 0 : kGroupLaneW);
            for (const Track* pt : parents) {
                const int w = std::min(kCompositeIndent, h.strip.left() - x);
                if (w <= 0) break;
                int pi = 0;
                for (size_t k = 0; k < pr.tracks.size(); ++k)
                    if (&pr.tracks[k] == pt) pi = (int)k;
                p.fillRect(QRect(x, h.all.top(), w, h.all.height()), trackColor(*pt, pi));
                x += w;
            }
        }
        {
            const bool menuHot = hot && hover.part == Part::HeaderMenu;
            if (menuHot) p.fillRect(h.menu, QColor(255, 255, 255, 50));
            p.save();
            outlined(p, [&](const QColor& col) { drawMenuIcon(p, QRectF(h.menu), col); });
            p.restore();
            if (r.h >= 40) {
                p.setFont(number);
                const QString n = QString::number(r.index + 1);
                const QRect nr(h.strip.left() + 3, h.strip.top() + (r.video ? 20 : 24), 12, 16);
                p.setPen(QColor(0, 0, 0, 170));
                p.drawText(nr.translated(1, 1), Qt::AlignLeft | Qt::AlignTop, n);
                p.setPen(QColor(255, 255, 255));
                p.drawText(nr, Qt::AlignLeft | Qt::AlignTop, n);
                const int nw = QFontMetrics(number).horizontalAdvance(n);
                drawKindIcon(p, QPointF(nr.left() + nw + 1.5, nr.top() + 8.5), r.video);
                if (tr.adjustment) {
                    const QPointF ac(nr.left() + nw + 6.0, nr.top() + 13.5);
                    p.save();
                    p.setRenderHint(QPainter::Antialiasing, true);
                    p.setPen(QPen(QColor(20, 20, 20), 1.0));
                    p.setBrush(QColor(240, 240, 240));
                    p.drawEllipse(ac, 4.5, 4.5);
                    p.setBrush(QColor(20, 20, 20));
                    p.drawPie(QRectF(ac.x() - 4.5, ac.y() - 4.5, 9.0, 9.0), 90 * 16, 180 * 16);
                    p.restore();
                }
            }
        }

        const QColor text = kText;
        if (!(naming == Naming::Track && renaming == r.id) && h.name.width() > 8) {
            if (hot && hover.part == Part::HeaderName) {
                p.setPen(QColor(110, 110, 110));
                p.setBrush(QColor(0, 0, 0, 40));
                p.drawRect(h.name.adjusted(-2, 0, 0, -1));
            }
            if (!tr.name.empty() && !minimized.count(tr.id)) {      // VEGAS shows no name on a minimised track
                p.setFont(q->font());
                p.setPen(current ? kTextOnLight : text);
                p.drawText(h.name.adjusted(1, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                           nameMetrics.elidedText(QString::fromStdString(tr.name), Qt::ElideRight, h.name.width() - 2));
            }
        }

        bool bad = false;
        for (const FxSlot& s : tr.fx)
            if (!app.fx.error(s.id).empty()) bad = true;
        if (!h.motion.isEmpty()) drawHeaderButton(p, h.motion, Icon::Motion, !tr.motion.empty(), hot && hover.part == Part::HeaderMotion, QColor(24, 24, 24));
        if (!h.fx.isEmpty()) drawHeaderButton(p, h.fx, Icon::Fx, !tr.fx.empty(), hot && hover.part == Part::HeaderFx, bad ? QColor(150, 20, 10) : QColor(24, 24, 24));
        if (!h.fxArrow.isEmpty()) {
            if (hot && hover.part == Part::HeaderFxArrow) p.fillRect(h.fxArrow.adjusted(0, 2, 0, -2), QColor(255, 255, 255, 40));
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(current ? QColor(30, 30, 30) : QColor(220, 220, 220));
            const QPointF ac(h.fxArrow.center().x() + 0.5, h.fxArrow.center().y() + 1.0);
            p.drawPolygon(QPolygonF() << QPointF(ac.x() - 3.0, ac.y() - 1.5) << QPointF(ac.x() + 3.0, ac.y() - 1.5) << QPointF(ac.x(), ac.y() + 2.0));
            p.restore();
        }
        if (!h.parentMotion.isEmpty())
            drawHeaderButton(p, h.parentMotion, Icon::Motion, !tr.parentMotion.empty(), hot && hover.part == Part::HeaderParentMotion, QColor(24, 24, 24));
        if (!h.parentComp.isEmpty())
            drawCompButton(p, h.parentComp, CompIcon::Mode, tr.parentComposite != "srcalpha", true, hot && hover.part == Part::HeaderParentComp);
        if (!h.compMode.isEmpty()) drawCompButton(p, h.compMode, CompIcon::Mode, tr.composite != "srcalpha", true, hot && hover.part == Part::HeaderCompMode);
        if (!h.compChild.isEmpty() || !h.compParent.isEmpty()) {
            // (Make Compositing Child needs a video track above at its level or deeper; Make Compositing Parent, a child)
            std::vector<const Track*> parents;
            const int depth = compositeDepth(tr, &parents);
            int above = -1;
            bool seen = false;
            for (const Track& o : pr.tracks) {
                if (o.type != TrackType::Video) continue;
                if (o.id == tr.id) { seen = true; break; }
                above = compositeDepth(o);
            }
            const bool canChild = seen && above >= 0 && depth <= above;
            if (!h.compChild.isEmpty()) drawCompButton(p, h.compChild, CompIcon::Child, false, canChild, hot && hover.part == Part::HeaderCompChild);
            if (!h.compParent.isEmpty()) drawCompButton(p, h.compParent, CompIcon::Parent, false, depth > 0, hot && hover.part == Part::HeaderCompParent);
        }
        if (!h.autoBtn.isEmpty()) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(tr.automation ? QColor(255, 255, 255) : QColor(30, 30, 30), tr.automation ? 1.4 : 1.0));
            QColor fill = tr.automation ? QColor(96, 150, 220) : QColor(150, 150, 150);
            if (hot && hover.part == Part::HeaderAuto) fill = fill.lighter(118);
            p.setBrush(fill);
            p.drawEllipse(QRectF(h.autoBtn).adjusted(0.5, 0.5, -0.5, -0.5));
            p.restore();
            drawAutoIcon(p, h.autoBtn, tr.automation, tr.automationMode);
            drawAutoArrow(p, h.autoBtn);
        }
        if (!h.arm.isEmpty()) drawHeaderButton(p, h.arm, Icon::Arm, app.armedTracks.count(tr.id) != 0, hot && hover.part == Part::HeaderArm, QColor());
        const bool muteShown = tr.automation ? shownAutomation(tr, "mute") >= 0.5 : tr.mute;
        drawHeaderButton(p, h.mute, Icon::Mute, muteShown, hot && hover.part == Part::HeaderMute, QColor());
        if (tr.automation) p.fillRect(QRectF(h.mute.left() + 4, h.mute.bottom() + 1, h.mute.width() - 8, 1.5), QColor(255, 176, 60));
        drawHeaderButton(p, h.solo, Icon::Solo, tr.solo, hot && hover.part == Part::HeaderSolo, QColor());

        p.setFont(smallFont);
        if (!h.level.isEmpty()) {
            const bool levelHot = (hot && hover.part == Part::HeaderLevel) || (drag.kind == Drag::Level && drag.hit.track == r.id);
            const double lv = tr.automation ? shownAutomation(tr, "volume") : tr.level;
            const double ls = r.video ? clampd(lv, 0.0, 1.0) : volumeToSlider(lv);
            drawSlider(p, h.level, ls, false, levelHot, current);
            if (tr.automation) drawAutoKnob(p, h.level, ls);
            if (!h.levelCaption.isEmpty()) {
                p.setPen(text);
                p.drawText(h.levelCaption, Qt::AlignVCenter | Qt::AlignLeft, r.video ? QString("Level:") : QString("Vol:"));
            }
            if (!h.levelValue.isEmpty()) {
                // (VEGAS: a muted audio track's volume reads MUTED, in yellow)
                if (!r.video && muteShown) {
                    p.setPen(QColor(240, 200, 40));
                    p.drawText(h.levelValue, Qt::AlignVCenter | Qt::AlignLeft, QString("MUTED"));
                } else {
                    p.setPen(text);
                    p.drawText(h.levelValue, Qt::AlignVCenter | Qt::AlignLeft, levelText(r.video, lv));
                }
            }
        }
        if (!h.pan.isEmpty()) {
            const bool panHot = (hot && hover.part == Part::HeaderPan) || (drag.kind == Drag::Pan && drag.hit.track == r.id);
            const double pv = tr.automation ? shownAutomation(tr, "pan") : tr.pan;
            drawSlider(p, h.pan, clampd((pv + 1.0) * 0.5, 0.0, 1.0), true, panHot, current);
            if (tr.automation) drawAutoKnob(p, h.pan, clampd((pv + 1.0) * 0.5, 0.0, 1.0));
            p.setPen(text);
            if (!h.panCaption.isEmpty()) p.drawText(h.panCaption, Qt::AlignVCenter | Qt::AlignLeft, QString("Pan:"));
            p.drawText(h.panValue, Qt::AlignVCenter | Qt::AlignLeft, panText(pv));
        }
        if (!h.sendLabel.isEmpty())
            if (const Bus* sb = sendShown(tr)) {
                double sl = 0.0;
                bool pre = !sb->assignable;
                for (const Send& s : tr.sends)
                    if (s.bus == sb->id) {
                        sl = s.level;
                        pre = s.preFader;
                    }
                p.setFont(smallFont);
                const QString name = QString::fromStdString(sb->name) + ":";
                drawTextButton(p, h.sendLabel, QFontMetrics(smallFont).elidedText(name, Qt::ElideRight, h.sendLabel.width() - 4), false, QColor(),
                               hot && hover.part == Part::HeaderSendLabel);
                if (!h.sendValue.isEmpty()) {
                    p.setPen(text);
                    p.drawText(h.sendValue, Qt::AlignVCenter | Qt::AlignLeft, sendLevelText(sl));
                }
                if (!h.send.isEmpty())
                    drawSlider(p, h.send, volumeToSlider(sl), false, (hot && hover.part == Part::HeaderSend) || (drag.kind == Drag::Send && drag.hit.track == r.id), current);
                // Pre/Post: the send taken before or after the track's fader, with VEGAS's circling-arrow mark where
                // the button is wide enough
                const QRect pp = h.sendPrePost;
                p.save();
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setPen(QPen(hot && hover.part == Part::HeaderSendPrePost ? QColor(200, 200, 204) : QColor(22, 22, 24), 1.0));
                p.setBrush(QColor(38, 38, 40));
                p.drawRoundedRect(QRectF(pp).adjusted(0.5, 0.5, -0.5, -0.5), 3.0, 3.0);
                QRect tr2 = pp;
                if (pp.width() >= 40) {
                    const QPointF ic(pp.left() + 9.5, pp.center().y() + 0.5);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(pre ? QColor(236, 160, 60) : QColor(90, 200, 90), 1.6));
                    p.drawArc(QRectF(ic.x() - 4.5, ic.y() - 4.5, 9.0, 9.0), 60 * 16, 290 * 16);
                    p.setPen(QPen(QColor(235, 235, 235), 1.2));
                    p.drawEllipse(ic, 1.6, 1.6);
                    tr2.setLeft(pp.left() + 18);
                }
                p.restore();
                p.setPen(QColor(226, 226, 230));
                p.drawText(tr2, Qt::AlignCenter, pre ? QString("Pre") : QString("Post"));
            }
        if (!h.meter.isEmpty()) {
            if (!h.meterCaption.isEmpty()) {
                p.setFont(smallFont);
                p.setPen(text);
                p.drawText(h.meterCaption, Qt::AlignVCenter | Qt::AlignLeft, QString("Out"));
            }
            drawMeter(p, h.meter, h.meterVertical, nullptr);
        }
        if (!h.fade.isEmpty()) {
            const bool fadeHot = (hot && hover.part == Part::HeaderFade) || (drag.kind == Drag::Fade && drag.hit.track == r.id);
            const double fv = shownAutomation(tr, "fadecolor");
            drawSlider(p, h.fade, clampd((fv + 1.0) * 0.5, 0.0, 1.0), true, fadeHot, current);
            drawAutoKnob(p, h.fade, clampd((fv + 1.0) * 0.5, 0.0, 1.0));
        }
        if (!h.phase.isEmpty()) {
            p.setFont(smallFont);
            drawTextButton(p, h.phase, QString::fromUtf8("\u00d8"), tr.invertPhase, QColor(96, 150, 220), hot && hover.part == Part::HeaderPhase);
            drawTextButton(p, h.bus, QFontMetrics(smallFont).elidedText(busLabel(tr), Qt::ElideRight, h.bus.width() - 6), tr.output != 0, QColor(96, 150, 220),
                           hot && hover.part == Part::HeaderBus);
        }
        if (!h.surround.isEmpty()) drawSmallSurround(p, h.surround, tr.surround,
                                                     (hot && hover.part == Part::HeaderSurround) || (drag.kind == Drag::SurroundPoint && drag.hit.track == r.id));
        if (drop.ok && !drop.event && drop.track == r.id && (drop.kind == DropKind::AudioFx || drop.kind == DropKind::VideoFx)) {
            p.setPen(QPen(kDrop, 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawRect(h.all.adjusted(1, 1, -2, -2));
        }
        });
    }
    paintGroupRows(p, clip, false);
    // When the track list has the keyboard (a click on a header; Tab goes back), the current track's header is outlined,
    // as a focused item in a list is, rather than the whole column.
    if (trackListFocus && q->hasFocus())
        for (const Row& r : rows) {
            if (r.id != app.currentTrack) continue;
            const HeaderRects h = headerRects(r);
            if (!h.all.intersects(c)) break;
            p.setPen(QPen(kSnapLine, 1.0, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(h.all.adjusted(kHeaderMargin, 0, -kHeaderGap - 1, -1));
            break;
        }
    for (const BusRow& b : busRows) {
        const QRect all(0, busTop(b), headerW, b.h);
        if (!all.intersects(c)) continue;
        const int bx = kHeaderMargin + kStripW + 1, br = headerW - kHeaderGap;
        const bool hot = hover.part == Part::BusHeader && hover.bus == b.owner;
        p.fillRect(QRect(bx, all.top() + 1, br - bx, b.h - 1), hot ? QColor(60, 60, 64) : QColor(52, 52, 56));
        p.fillRect(QRect(kHeaderMargin, all.top() + 1, kStripW, b.h - 1), b.video ? QColor(96, 96, 128) : QColor(92, 116, 96));
        drawKindIcon(p, QPointF(kHeaderMargin + 7.0, all.top() + 8.0), b.video);
        p.setFont(q->font());
        p.setPen(kText);
        p.drawText(QRect(bx + 4, all.top() + 3, br - bx - 8, 17), Qt::AlignVCenter | Qt::AlignLeft,
                   nameMetrics.elidedText(b.name, Qt::ElideRight, br - bx - 8));
        QString sub;
        if (b.owner.kind == EnvelopeOwner::Master) sub = QString("Volume: %1").arg(levelText(false, pr.masterVolume));
        else if (const Bus* bus = b.owner.kind == EnvelopeOwner::Bus ? pr.findBus(b.owner.id) : nullptr) sub = QString("Volume: %1").arg(levelText(false, bus->level));
        else sub = QString("Video output");
        p.setFont(smallFont);
        p.setPen(kDimText);
        p.drawText(QRect(bx + 4, all.top() + 22, br - bx - 8, 14), Qt::AlignVCenter | Qt::AlignLeft, sub);
        p.fillRect(QRect(0, all.bottom(), headerW, 1), kLine);
    }
    const bool gapHot = hover.part == Part::HeaderGap || drag.kind == Drag::HeaderWidth;
    p.fillRect(QRect(headerW - kHeaderGap, c.top(), kHeaderGap, c.height()), gapHot ? QColor(60, 60, 60) : kLine);
    p.restore();
}

void TimelineWidget::Impl::paintRuler(QPainter& p, const QRect& clip)
{
    const QRect c = QRect(headerW, 0, viewW(), kTopH).intersected(clip);
    if (c.isEmpty()) return;
    const Project& pr = app.project();
    p.save();
    p.setClipRect(c);
    p.fillRect(QRect(c.left(), 0, c.width(), kTopH), kRulerBg);
    p.fillRect(QRect(c.left(), 0, c.width(), 1), kLightLine);
    p.fillRect(QRect(c.left(), kRulerTop - 2, c.width(), 1), kLine);
    p.fillRect(QRect(c.left(), kRulerTop - 1, c.width(), 1), kLightLine);

    // the time selection: a bar between its two yellow flags (navy while looping is on); with none, VEGAS still shows
    // the flag where the last one began
    p.setRenderHint(QPainter::Antialiasing, false);
    const bool region = app.loopEnd > app.loopStart;
    const double x0 = clampd(std::floor(xAtF(app.loopStart)), -1e6, 1e6);
    const double x1 = clampd(std::floor(xAtF(app.loopEnd)), -1e6, 1e6);
    const QColor flag = app.loopOn ? kLoopOn : kLoopOff;
    const double fy = kRulerTop - 2 - 7;
    // as VEGAS 18: looping on, a navy bar the flags' height between them; off, the strip only a shade darker there
    if (region) p.fillRect(QRectF(x0, fy, std::max(1.0, x1 - x0 + 1.0), 7.0), app.loopOn ? kLoopBar : QColor(0, 0, 0, 46));
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(flag);
    QPolygonF a;
    a << QPointF(x0, fy) << QPointF(x0 + 7.0, fy) << QPointF(x0, fy + 7.0);
    p.drawPolygon(a);
    if (region) {
        QPolygonF b;
        b << QPointF(x1 + 1.0, fy) << QPointF(x1 + 1.0 - 7.0, fy) << QPointF(x1 + 1.0, fy + 7.0);
        p.drawPolygon(b);
    }
    p.setRenderHint(QPainter::Antialiasing, false);

    const QFontMetrics fm(smallFont);
    p.setFont(smallFont);
    for (size_t k = 0; k < pr.markers.size(); ++k) {
        const Project::Marker& m = pr.markers[k];
        const QColor col = markerColor(m);
        const QRectF tag = markerTag((int)k, m);
        const bool hot = hover.marker == m.id;
        if (m.region) {
            const double xe = xAtF(m.time + m.length);
            p.fillRect(QRectF(tag.left(), kLoopTop - 2.0, std::max(0.0, xe - tag.left()), 2.0), QColor(col.red(), col.green(), col.blue(), 150));
            const QRectF end = regionEndTag(m);
            p.fillRect(end, hover.part == Part::RegionEndTag && hot ? col.lighter(130) : col);
        }
        if (tag.right() < c.left() - 200 || tag.left() > c.right()) continue;
        p.fillRect(tag, hot && hover.part == Part::MarkerTag ? col.lighter(130) : col);
        if (markerTool && selMarkers.count(m.id)) {
            p.setPen(QPen(QColor(255, 255, 255), 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawRect(tag.adjusted(0.5, 0.5, -0.5, -0.5));
        }
        p.setPen(QColor(16, 16, 16));
        p.drawText(tag, Qt::AlignCenter, markerLabel((int)k, m));
        if (!m.name.empty()) {
            double limit = lanesRight() - 1;
            for (const auto& o : pr.markers)
                if (o.id != m.id && o.time > m.time) limit = std::min(limit, xAtF(o.time));
            const double w = limit - tag.right() - 6.0;
            if (w > 12) {
                p.setPen(QColor(232, 232, 232));
                p.drawText(QRectF(tag.right() + 3.0, tag.top(), w, tag.height()), Qt::AlignVCenter | Qt::AlignLeft,
                           fm.elidedText(QString::fromStdString(m.name), Qt::ElideRight, (int)w));
            }
        }
    }

    const double f = fps();
    const double labelW = rulerLabelWidth();
    const int64_t step = rulerStepNow(pps);
    const int64_t minor = step / rulerDivisions(step, pps, f);
    p.setPen(kRulerText);
    p.setFont(rulerFont);
    const QFontMetrics rm(rulerFont);
    for (int64_t k = std::max<int64_t>(0, (int64_t)std::floor(timeAtF(c.left() - labelW) * f / (double)minor));; ++k) {
        const int64_t frames = k * minor;
        const double t = (double)frames / f;
        const double x = std::floor(xAtF(t));
        if (x > c.right()) break;
        if (frames % step == 0) {
            p.fillRect(QRectF(x, kRulerTop + 4.0, 1.0, kRulerH - 4.0), kRulerText);
            p.drawText(QPointF(x + 2.0, kRulerTop + 2.0 + rm.ascent()), QString::fromStdString(rulerLabelText(pr, t, step)));
        } else {
            p.fillRect(QRectF(x, kTopH - 4.0, 1.0, 4.0), kRulerText);
        }
    }
    p.restore();
}

// The edit cursor shown while playing (-1: none): where play started or the timeline was last clicked, left standing
// while the playback cursor moves on, as VEGAS
double TimelineWidget::Impl::editCursorTime() const
{
    return playback ? playback->editCursor() : -1.0;
}

bool TimelineWidget::Impl::playingNow() const { return playback && playback->playing(); }

void TimelineWidget::Impl::paintCursor(QPainter& p, const QRect& clip)
{
    const QRect c = QRect(headerW, 0, viewW(), std::max(0, lanesBottom())).intersected(clip);
    if (c.isEmpty()) return;
    // the edit cursor, as VEGAS 18 draws it: a dark line like the playback cursor's but without a head, from the ruler
    // through the tracks (under the playback cursor where they meet)
    const double edit = editCursorTime();
    if (edit >= 0) {
        const double ex = std::floor(clampd(xAtF(edit), -1e7, 1e7));
        if (ex >= headerW - 2 && ex <= lanesRight() + 2) {
            p.save();
            p.setClipRect(c);
            p.fillRect(QRectF(ex, kRulerTop, 1.0, lanesBottom() - kRulerTop), kCursorLine);
            p.restore();
        }
    }
    const double x = std::floor(xAtF(app.cursor()));
    if (x < headerW - 8 || x > lanesRight() + 8) return;
    p.save();
    p.setClipRect(c);
    // while playing VEGAS 18 draws the moving cursor's line light grey, so it stands apart from the black edit cursor
    // left where play started (its recordings: 212,212,212 over the lanes and the events alike)
    p.fillRect(QRectF(x, kRulerTop, 1.0, lanesBottom() - kRulerTop), playingNow() ? kPlayCursorLine : kCursorLine);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath head;
    head.addRoundedRect(QRectF(x - 5.5, kRulerTop + 0.5, 12.0, 10.0), 2.0, 2.0);
    QPolygonF tip;
    tip << QPointF(x - 3.0, kRulerTop + 10.0) << QPointF(x + 4.0, kRulerTop + 10.0) << QPointF(x + 0.5, kRulerTop + 14.0);
    head.addPolygon(tip);
    head = head.simplified();
    p.setPen(QPen(QColor(20, 20, 20), 1.0));
    p.setBrush(QColor(255, 255, 255));
    p.drawPath(head);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(20, 20, 20));
    p.drawRect(QRectF(x - 2.0, kRulerTop + 3.0, 1.5, 4.0));
    p.drawRect(QRectF(x + 1.5, kRulerTop + 3.0, 1.5, 4.0));
    p.restore();
}

void TimelineWidget::Impl::paintCorners(QPainter& p, const QRect& clip)
{
    const QRect corner(0, 0, headerW, kTopH);
    if (corner.intersects(clip)) {
        p.save();
        p.setClipRect(corner.intersected(clip));
        p.fillRect(corner, timeBack.isValid() ? timeBack : kPanel);
        p.fillRect(QRect(0, 0, headerW, 1), kHeaderCurrent);
        p.fillRect(QRect(0, kTopH - 1, headerW, 1), kLine);
        p.fillRect(QRect(headerW - kHeaderGap, 1, kHeaderGap, kTopH), kLine);
        p.setFont(labelFont);
        p.setPen(kText);
        const QRect inner(4, 1, headerW - kHeaderGap - 8, kTopH - 2);
        p.drawText(QRect(inner.left(), 2, inner.width(), 13), Qt::AlignLeft | Qt::AlignVCenter,
                   elidedFormatName(labelFont, timeFormatName(), inner.width()));
        for (int gy = 22; gy <= kTopH - 8; gy += 4) p.fillRect(QRect(5, gy, 2, 2), QColor(88, 88, 88));
        QFont f = q->font();
        const QString text = timeDisplayText();
        // over 100 fps a frame number can have three digits: size for them, so the size doesn't change at frame 100
        QString sizing = sizingText(text);
        if (fps() > 100.5 && sizing.size() == 11 && (sizing[8] == QChar(':') || sizing[8] == QChar(';'))) sizing += QChar('8');
        f.setPixelSize(fittingPixelSize(q->font(), false, sizing, inner.width() - 6, vegasPx(20)));
        p.setFont(f);
        p.setPen(timeText.isValid() ? timeText : kTimeText);
        p.drawText(QRect(inner.left(), 15, inner.width() - 2, kTopH - 17), Qt::AlignRight | Qt::AlignVCenter, text);
        paintedTimeText = text;
        p.restore();
    }
    const int w = q->width(), h = q->height();
    p.fillRect(QRect(0, lanesBottom(), headerW, h - lanesBottom()).intersected(clip), kWindow);
    p.fillRect(QRect(lanesRight(), 0, w - lanesRight(), kLoopTop).intersected(clip), kWindow);
}

QString TimelineWidget::Impl::tipAt(const QPointF& pos) const
{
    const Hit h = hitTest(pos);
    const Project& pr = app.project();
    auto chain = [&](const FxChain& fx, const QString& title) {
        QString s = title;
        for (const FxSlot& f : fx) {
            const std::string err = app.fx.error(f.id);
            s += QString("\n%1%2").arg(QString::fromStdString(fxSlotLabel(f)), err.empty() ? QString() : QString(" - %1").arg(QString::fromStdString(err)));
        }
        return s;
    };
    switch (h.part) {
    case Part::HeaderArm: return QString("Arm for Record (Ctrl+Alt+R)");
    case Part::HeaderSurround: return QString("Surround Pan (drag the point; double-click: the Surround Panner, Ctrl+Alt+3)");
    case Part::HeaderMute: return QString("Mute (Z) - Ctrl+click: this track alone, or none");
    case Part::HeaderAuto: return QString("Automation Settings (its arrow: Off, Read, Automation Write (Touch), Automation Write (Latch))");
    case Part::HeaderFade: return QString("Fade to color (automation)");
    case Part::HeaderPhase: return QString("Invert Track Phase");
    case Part::HeaderBus: return QString("Bus: where the track's sound goes");
    case Part::HeaderSendLabel: return QString("Choose the bus or assignable FX the slider sends to");
    case Part::HeaderSend:
        if (const Track* t = findTrackConst(h.track))
            if (const Bus* b = sendShown(*t)) {
                double level = 0;
                for (const Send& s : t->sends)
                    if (s.bus == b->id) level = s.level;
                return QString("%1: %2").arg(QString::fromStdString(b->name), sendLevelText(level));
            }
        return QString();
    case Part::HeaderSendPrePost: return QString("Pre/Post: the send is taken before or after the track's volume fader");
    case Part::HeaderFxArrow: return QString("FX Automation");
    case Part::HeaderCompMode: return QString("Compositing Mode");
    case Part::HeaderCompChild: return QString("Make Compositing Child");
    case Part::HeaderCompParent: return QString("Make Compositing Parent");
    case Part::HeaderParentMotion: return QString("Parent Motion");
    case Part::HeaderParentComp: return QString("Parent Composite Mode");
    case Part::HeaderMeter: return QString("Track output meter (right-click for its settings)");
    case Part::HeaderGroupLane: return QString("Track group: click to select its tracks");
    case Part::GroupToggle: return QString("Collapse/Expand Track Group");
    case Part::GroupMute: return QString("Mute Track Group");
    case Part::GroupSolo: return QString("Solo Track Group");
    case Part::GroupRow:
    case Part::GroupName: return QString("Track group: click to select its tracks");
    case Part::HeaderSolo: return QString("Solo (X)");
    case Part::HeaderMotion: return QString("Track Motion");
    case Part::TrackKey: return QString("Track Motion keyframe: drag to move it, double-click for Track Motion, right-click for its type");
    case Part::HeaderMenu: return QString("Track menu");
    case Part::HeaderGap: return QString("Drag to make the track headers wider or narrower");
    case Part::HeaderEdge: return QString("Drag to make the track taller or shorter (all the selected tracks, if it is one of them)");
    case Part::EventCrop: return QString("Event Pan/Crop");
    case Part::EventGen: return QString("Generated Media");
    case Part::EventMenu: return QString("Event menu");
    case Part::EventSnap: {
        const Event* se = pr.findEvent(h.event);
        return QString("Snap offset: %1")
            .arg(QString::fromStdString(timecode(se ? se->snapOffset : 0.0, fps())));
    }
    case Part::MarkerTag:
    case Part::RegionEndTag: {
        const int k = markerIndex(h.marker);
        if (k < 0) return QString();
        const Project::Marker& m = pr.markers[(size_t)k];
        QString s = QString("%1 %2%3\n%4").arg(m.region ? "Region" : "Marker").arg(k + 1)
                        .arg(m.name.empty() ? QString() : QString(": %1").arg(QString::fromStdString(m.name)))
                        .arg(QString::fromStdString(rulerTime(pr, m.time)));
        if (m.region) s += QString(" - %1").arg(QString::fromStdString(rulerTime(pr, m.time + m.length)));
        return s;
    }
    case Part::HeaderFx:
        for (const Track& t : pr.tracks)
            if (t.id == h.track) return chain(t.fx, "Track FX");
        return QString();
    case Part::HeaderLevel:
        for (const Track& t : pr.tracks)
            if (t.id == h.track) return QString(t.type == TrackType::Video ? "Level: %1" : "Volume: %1").arg(levelText(t.type == TrackType::Video, t.level));
        return QString();
    case Part::HeaderPan:
        for (const Track& t : pr.tracks)
            if (t.id == h.track) return QString("Pan: %1").arg(panText(t.pan));
        return QString();
    case Part::EventFx:
        if (const Event* e = pr.findEvent(h.event)) return chain(e->fx, "Event FX");
        return QString();
    case Part::EnvPoint:
    case Part::EnvLine: {
        EnvLane L;
        if (!envLaneOf(h.env, &L)) return QString();
        QString name = envelopeName(h.env.kind);
        if (h.env.kind == "fx") name += QString(": %1").arg(QString::fromStdString(h.env.param));
        if (h.env.kind == "send")
            if (const Bus* b = pr.findBus(h.env.target)) name += QString(" to %1").arg(QString::fromStdString(b->name));
        if (h.part == Part::EnvPoint && h.point < (int)L.env->points.size()) {
            const EnvPoint& pt = L.env->points[(size_t)h.point];
            return QString("%1: %2\n%3 (%4)").arg(name, envValueText(h.env.kind, pt.value), QString::fromStdString(rulerTime(pr, L.origin + pt.time)),
                                                 QString(kCurveNames[std::max(0, std::min(pt.curve, (int)CurveHold))]));
        }
        return QString("%1: %2\nDouble-click to add a point").arg(name, envValueText(h.env.kind, envValueAt(L, timeAtF(pos.x()))));
    }
    case Part::BusHeader: return QString("Bus track: right-click for its envelopes");
    case Part::FadeIn: return QString("Fade In");
    case Part::FadeOut: return QString("Fade Out");
    case Part::EventGain:
        if (const Event* e = pr.findEvent(h.event)) {
            const Row* gr = rowOf(h.track);
            return gainText(gr && gr->video, e->gain);
        }
        return QString();
    case Part::EventBody:
        if (const Event* e = pr.findEvent(h.event)) {
            QString s = QString("%1\nStart %2   Length %3").arg(QString::fromStdString(e->name), QString::fromStdString(rulerTime(pr, e->start)), QString::fromStdString(timecode(e->length, fps())));
            if (std::fabs(e->rate - 1.0) > 1e-6) s += QString::fromStdString(strfmt("\nPlayback Rate %d%%", (int)std::lround(e->rate * 100.0)));
            if (!e->transition.kind.empty()) s += QString("\nTransition: %1").arg(QString::fromStdString(e->transition.name));
            return s;
        }
        return QString();
    default: return QString();
    }
}

}  // namespace app
}  // namespace reno
