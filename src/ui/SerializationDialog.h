// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDialog>

#include "core/SerializationConfig.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

// Configure the auto serial-number production mode. Edits a SerializationConfig;
// the result is read back via config() after the dialog is accepted.
class SerializationDialog : public QDialog {
    Q_OBJECT
public:
    // `buffer` is the current memory image, used by the live Preview button.
    SerializationDialog(const SerializationConfig &cfg, const QByteArray &buffer,
                        QWidget *parent = nullptr);
    SerializationConfig config() const;

private:
    QCheckBox *m_enabled = nullptr;
    QLineEdit *m_address = nullptr;
    QSpinBox *m_width = nullptr;
    QComboBox *m_format = nullptr;
    QLineEdit *m_start = nullptr;
    QLineEdit *m_step = nullptr;
    QLabel *m_currentLabel = nullptr;
    QLineEdit *m_logPath = nullptr;
    quint64 m_current = 0;  // tracked separately; Reset sets it to start
    QByteArray m_buffer;    // current image, for the Preview button
};
