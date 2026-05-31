// SPDX-License-Identifier: GPL-3.0-or-later
#include "ZifSocketView.h"

#include <QPainter>
#include <QPainterPath>
#include <QFontMetrics>
#include <algorithm>
#include <cmath>

#include "ThemeManager.h"

ZifSocketView::ZifSocketView(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(280, 700);
    setAutoFillBackground(true);
    connect(&ThemeManager::instance(), &ThemeManager::changed,
            this, qOverload<>(&QWidget::update));
}

void ZifSocketView::setChip(const ChipEntry *chip)
{
    m_chip = chip;
    update();
}

void ZifSocketView::setProgrammerModel(const QString &model)
{
    if (m_model == model)
        return;
    m_model = model;
    update();
}

ZifSocketView::SocketLayout ZifSocketView::socketLayout() const
{
    // T48 (verified by photo): 48-pin, chip top, notch up, pin 1 top-left.
    // T56: 56-pin, chip top (far from lever) but pin 1 faces the lever → 180°.
    // TL866-family: 40-pin, chip bottom (near lever), 180° → notch down.
    // T76 and unknown fall back to the T48 layout.
    if (m_model.startsWith("TL866")) return {40, /*chipAtTop=*/false, /*notchUp=*/false};
    if (m_model == "T56")            return {56, /*chipAtTop=*/true,  /*notchUp=*/false};
    return {48, /*chipAtTop=*/true, /*notchUp=*/true};
}

QSize ZifSocketView::sizeHint() const { return {320, 780}; }
QSize ZifSocketView::minimumSizeHint() const { return {260, 660}; }

void ZifSocketView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const Theme &t = ThemeManager::instance().theme();
    const SocketLayout sl = socketLayout();
    const int socketPins = sl.pins;
    const int perSide = socketPins / 2;
    const QRect r = rect().adjusted(8, 8, -8, -8);

    // Header line.
    const QString title = m_chip
        ? QString("%1  %2  (%3 pins)").arg(m_chip->name, m_chip->package)
                                       .arg(m_chip->pinCount)
        : QString("(no chip selected)");
    p.setPen(palette().windowText().color());
    QFont f = p.font();
    f.setBold(true);
    p.setFont(f);
    const int headerH = QFontMetrics(f).height() + 6;
    p.drawText(QRect(r.left(), r.top(), r.width(), headerH),
               Qt::AlignHCenter | Qt::AlignTop, title);
    f.setBold(false);
    p.setFont(f);

    // Socket geometry — reserve ~120 px below for the lever drawing.
    const QRect socketArea = r.adjusted(0, headerH + 4, 0, -120);
    const int gap = std::max(8, socketArea.width() / 8);
    const int pinW = std::max(18, (socketArea.width() - gap) / 8);
    const int pinH = std::max(10, socketArea.height() / (perSide + 2));
    const int totalH = pinH * perSide;
    const int yStart = socketArea.top() + (socketArea.height() - totalH) / 2;

    const int leftColX = socketArea.left() + socketArea.width() / 2 - gap / 2 - pinW;
    const int rightColX = socketArea.left() + socketArea.width() / 2 + gap / 2;

    QFont pf = p.font();
    pf.setPointSizeF(std::max(7.0, pf.pointSizeF() - 1.0));

    // Outer socket body.
    const int bodyMargin = 12;
    QRect socketBody(leftColX - bodyMargin,
                     yStart - bodyMargin,
                     (rightColX + pinW) - (leftColX) + 2 * bodyMargin,
                     totalH + 2 * bodyMargin);
    QColor socketColor = t.socketBody;
    p.setBrush(socketColor);
    p.setPen(QPen(socketColor.darker(150), 1.0));
    p.drawRoundedRect(socketBody, 8, 8);

    // "IC↑" indicator on the LEFT side, near the TOP — matches the silkscreen
    // arrow on the physical T48 socket. Only drawn for the T48-style top/notch-up
    // layout; the pin-1 dot + notch convey orientation on the other models.
    if (sl.notchUp) {
        const int ax = socketBody.left() - 18;
        const int ay = socketBody.top() + 8;
        QFont af = p.font();
        af.setBold(true);
        af.setPointSizeF(std::max(8.0, af.pointSizeF()));
        p.setFont(af);
        p.setPen(t.socketText);
        // arrow ↑
        QPainterPath arrow;
        arrow.moveTo(ax, ay + 14);
        arrow.lineTo(ax, ay + 4);
        arrow.moveTo(ax - 4, ay + 8);
        arrow.lineTo(ax, ay + 4);
        arrow.lineTo(ax + 4, ay + 8);
        p.strokePath(arrow, QPen(t.socketText, 1.6));
        p.drawText(QPoint(ax - 8, ay + 28), "IC");
        p.setFont(pf);
    }

    // ZIF lever — thin stem exits to the RIGHT of the pin column and runs
    // straight DOWN into a pill-shaped thumb knob with a tiny ball at the
    // tip (matches the real T48 actuator).
    {
        // Just outside the right pin column.
        const QPoint exitPt(rightColX + pinW + 6,
                            socketBody.bottom() - 2);
        const int stemLen = 60;
        const QPoint stemEnd(exitPt.x(), exitPt.y() + stemLen);

        // Stem (vertical rod).
        p.save();
        p.setPen(QPen(t.leverStem, 8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(exitPt, stemEnd);
        p.restore();

        // Round ball at the end of the stem (thumb grip).
        const int ballR = 12;
        QPoint ballC(stemEnd.x(), stemEnd.y() + ballR);
        // Subtle radial highlight for depth.
        QRadialGradient rg(ballC.x() - ballR / 3.0, ballC.y() - ballR / 3.0,
                           ballR * 1.6);
        rg.setColorAt(0.0, t.leverBallHi);
        rg.setColorAt(1.0, t.leverBallLo);
        p.setBrush(rg);
        p.setPen(QPen(t.leverBallOutline, 1.0));
        p.drawEllipse(ballC, ballR, ballR);

        p.setPen(palette().placeholderText().color());
        p.drawText(QPoint(socketBody.left(), ballC.y() + ballR + 14),
                   "(ZIF lever)");
    }

    // Placement: the chip occupies `chipSide` rows of each column, justified to
    // the top (away from lever) or bottom (near lever) per the programmer. Rows
    // are 0-indexed from the top of the socket; ZIF pin 1 is always top-left.
    int chipPins = m_chip ? m_chip->pinCount : 0;
    if (chipPins < 4 || chipPins > socketPins || chipPins % 2 != 0)
        chipPins = 0;

    const int chipSide = chipPins / 2;
    const int usedStart = chipPins ? (sl.chipAtTop ? 0 : perSide - chipSide) : -1;
    const int usedEnd = chipPins ? (sl.chipAtTop ? chipSide - 1 : perSide - 1) : -2;

    // Pin rects by 0-indexed row from the top. The right column is numbered
    // bottom-to-top (pin perSide+1 at the bottom, pin socketPins at the top).
    auto zifLeftRect = [&](int idx /*1..perSide*/) {
        return QRect(leftColX, yStart + (idx - 1) * pinH, pinW, pinH - 2);
    };
    auto zifRightRect = [&](int idx /*perSide+1..socketPins*/) {
        const int row0 = socketPins - idx;  // socketPins->0 (top), perSide+1->perSide-1
        return QRect(rightColX, yStart + row0 * pinH, pinW, pinH - 2);
    };

    p.setFont(pf);

    QColor pinIdle = t.pinIdle;
    QColor pinActive = t.pinActive;

    for (int i = 1; i <= perSide; ++i) {
        const QRect L = zifLeftRect(i);
        const int row0 = i - 1;
        const bool activeL = chipPins && row0 >= usedStart && row0 <= usedEnd;
        p.setBrush(activeL ? pinActive : pinIdle);
        p.setPen(t.pinText);
        p.drawRect(L);
        p.drawText(L, Qt::AlignCenter, QString::number(i));
    }
    for (int i = perSide + 1; i <= socketPins; ++i) {
        const QRect R = zifRightRect(i);
        const int row0 = socketPins - i;
        const bool activeR = chipPins && row0 >= usedStart && row0 <= usedEnd;
        p.setBrush(activeR ? pinActive : pinIdle);
        p.setPen(t.pinText);
        p.drawRect(R);
        p.drawText(R, Qt::AlignCenter, QString::number(i));
    }

    // Chip body overlay.
    if (chipPins) {
        const int chipTop = yStart + usedStart * pinH - 2;
        const int chipBot = yStart + (usedEnd + 1) * pinH;
        QRect chipBody(leftColX + pinW + 2,
                       chipTop,
                       rightColX - (leftColX + pinW) - 4,
                       chipBot - chipTop);
        QColor body = t.chipBody;
        p.setBrush(body);
        p.setPen(QPen(body.lighter(180), 1.0));
        p.drawRoundedRect(chipBody, 4, 4);

        // Orientation marker. notchUp → notch on the top edge, pin 1 top-left;
        // notchDown (180°) → notch on the bottom edge, pin 1 bottom-right.
        const int dotR = std::max(3, pinH / 4);
        const QPoint pin1Center = sl.notchUp
            ? QPoint(chipBody.left() + dotR + 4, chipBody.top() + dotR + 4)
            : QPoint(chipBody.right() - dotR - 4, chipBody.bottom() - dotR - 4);
        p.setBrush(t.pin1Marker);
        p.setPen(Qt::NoPen);
        p.drawEllipse(pin1Center, dotR, dotR);

        // Notch: a window-coloured semicircle cut into the top or bottom edge.
        const int notchW = std::max(10, chipBody.width() / 6);
        const int notchH = std::max(4, dotR);
        const int notchY = sl.notchUp ? chipBody.top() : chipBody.bottom();
        const QRectF notchRect(chipBody.center().x() - notchW / 2.0,
                               notchY - notchH, notchW, notchH * 2.0);
        p.setBrush(palette().window());
        p.setPen(Qt::NoPen);
        // Lower semicircle (bulges down) for a top notch; upper for a bottom one.
        p.drawChord(notchRect, sl.notchUp ? 180 * 16 : 0, 180 * 16);

        // Caption: "1" beside the dot, kept inside the body.
        p.setPen(t.pin1Marker);
        QFont cf = p.font();
        cf.setBold(true);
        p.setFont(cf);
        const QPoint capPos = sl.notchUp
            ? QPoint(pin1Center.x() + dotR + 4, pin1Center.y() + 4)
            : QPoint(pin1Center.x() - dotR - 12, pin1Center.y() + 4);
        p.drawText(capPos, "1");
        p.setFont(pf);
    }

    // Footer hint.
    p.setPen(palette().windowText().color());
    QString hint;
    if (!m_chip) {
        hint = "Pick a chip to see placement";
    } else if (!chipPins) {
        hint = QString("Package %1 — no DIP-on-ZIF preview").arg(m_chip->package);
    } else if (m_chip->adapter) {
        hint = QString("Requires adapter (code %1)")
                   .arg(m_chip->adapter, 0, 16);
    } else {
        hint = "Top-align in ZIF socket, notch UP (pin 1 at IC↑ arrow)";
    }
    p.drawText(QRect(r.left(), socketBody.bottom() + 4, r.width(), 18),
               Qt::AlignHCenter | Qt::AlignTop, hint);
}
