// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDialog>

#include "core/SerializationConfig.h"

class QCheckBox;
class QSpinBox;

// Configures a mass-production run: how many chips, and whether each chip gets
// the next serial number. Accepting the dialog ("Start") begins the run.
class MassProductionDialog : public QDialog {
    Q_OBJECT
public:
    MassProductionDialog(const SerializationConfig &serial,
                         const QByteArray &buffer, QWidget *parent = nullptr);

    int chipCount() const;      // 0 = until stopped
    bool advanceSerial() const;
    bool verifyWrite() const;

private:
    QSpinBox *m_count = nullptr;
    QCheckBox *m_advanceSerial = nullptr;
    QCheckBox *m_verify = nullptr;
    SerializationConfig m_serial;
    QByteArray m_buffer;
};
