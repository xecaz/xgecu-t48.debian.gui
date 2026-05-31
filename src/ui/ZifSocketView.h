// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWidget>

#include "core/ChipDatabase.h"

class ZifSocketView : public QWidget {
    Q_OBJECT
public:
    explicit ZifSocketView(QWidget *parent = nullptr);

    void setChip(const ChipEntry *chip);
    // Detected programmer ("T48", "T56", "TL866II+", "TL866A", "TL866CS",
    // "T76", …). Drives the socket size and chip-insertion orientation.
    void setProgrammerModel(const QString &model);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    // Physical socket pin count + insertion convention for the active model.
    // A real DIP inserts only two ways (0°/180°), so notchUp fully determines
    // the pin-1 corner: up → top-left, down → bottom-right.
    struct SocketLayout {
        int pins;        // ZIF pin count (40 / 48 / 56)
        bool chipAtTop;  // true = chip seats away from the lever
        bool notchUp;    // true = notch faces away from the lever (pin 1 top-left)
    };
    SocketLayout socketLayout() const;

    const ChipEntry *m_chip = nullptr;
    QString m_model;  // empty until a programmer is detected (defaults to T48)
};
