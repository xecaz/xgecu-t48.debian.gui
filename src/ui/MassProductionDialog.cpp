// SPDX-License-Identifier: GPL-3.0-or-later
#include "MassProductionDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>

#include "HexPreviewDialog.h"

MassProductionDialog::MassProductionDialog(const SerializationConfig &serial,
                                           const QByteArray &buffer,
                                           QWidget *parent)
    : QDialog(parent), m_serial(serial), m_buffer(buffer)
{
    setWindowTitle("Mass production");

    auto *intro = new QLabel(
        "Program a run of chips, re-prompting after each one. Insert a fresh "
        "blank chip when asked, then continue.", this);
    intro->setWordWrap(true);

    m_count = new QSpinBox(this);
    m_count->setRange(0, 100000);
    m_count->setValue(0);
    m_count->setSpecialValueText("Until I stop");
    m_count->setSuffix(" chips");

    m_advanceSerial = new QCheckBox("Advance the serial number on each chip", this);
    m_advanceSerial->setChecked(m_serial.enabled);
    m_advanceSerial->setEnabled(m_serial.enabled);
    if (!m_serial.enabled)
        m_advanceSerial->setText("Advance the serial number on each chip "
                                 "(enable serial numbering first)");

    m_verify = new QCheckBox("Auto-verify each chip after writing", this);
    m_verify->setChecked(true);

    auto *form = new QFormLayout(this);
    form->addRow(intro);
    form->addRow("Number to program:", m_count);
    form->addRow(m_advanceSerial);
    form->addRow(m_verify);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btns->button(QDialogButtonBox::Ok)->setText("Start");
    auto *previewBtn = btns->addButton("Preview…", QDialogButtonBox::ActionRole);
    form->addRow(btns);

    connect(previewBtn, &QPushButton::clicked, this, [this] {
        if (m_buffer.isEmpty()) {
            HexPreviewDialog(QByteArray(), 0, 0, "No buffer to preview.", this).exec();
            return;
        }
        SerializationConfig c = m_serial;
        QByteArray copy = m_buffer;
        QString cap = "Buffer to be written (no serial number configured).";
        qsizetype hlStart = 0, hlLen = 0;
        if (c.enabled) {
            c.enabled = true;
            const QByteArray sn = c.render();
            if (patchSerial(copy, c)) {
                hlStart = c.address;
                hlLen = sn.size();
                cap = QString("Next serial 0x%1 highlighted at offset 0x%2.")
                          .arg(QString::fromLatin1(sn.toHex().toUpper()))
                          .arg(c.address, 0, 16);
            }
        }
        HexPreviewDialog(copy, hlStart, hlLen, cap, this).exec();
    });
    connect(btns, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

int MassProductionDialog::chipCount() const { return m_count->value(); }
bool MassProductionDialog::advanceSerial() const
{
    return m_advanceSerial->isChecked() && m_serial.enabled;
}
bool MassProductionDialog::verifyWrite() const { return m_verify->isChecked(); }
