// SPDX-License-Identifier: GPL-3.0-or-later
#include "SerializationDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>

#include "HexPreviewDialog.h"

namespace {
quint64 parseU64(const QString &t)
{
    const QString s = t.trimmed();
    bool ok = false;
    const quint64 v = s.startsWith("0x", Qt::CaseInsensitive)
                          ? s.mid(2).toULongLong(&ok, 16)
                          : s.toULongLong(&ok, 10);
    return ok ? v : 0;
}
}  // namespace

SerializationDialog::SerializationDialog(const SerializationConfig &cfg,
                                         const QByteArray &buffer,
                                         QWidget *parent)
    : QDialog(parent), m_current(cfg.current), m_buffer(buffer)
{
    setWindowTitle("Serial-number production");

    m_enabled = new QCheckBox("Patch a serial number into the buffer on each Write", this);
    m_enabled->setChecked(cfg.enabled);

    m_address = new QLineEdit(QString("0x%1").arg(cfg.address, 0, 16).toUpper(), this);

    m_width = new QSpinBox(this);
    m_width->setRange(1, 16);
    m_width->setSuffix(" bytes");
    m_width->setValue(cfg.width);

    m_format = new QComboBox(this);
    m_format->addItem("ASCII decimal", int(SerialFormat::AsciiDec));
    m_format->addItem("ASCII hex", int(SerialFormat::AsciiHex));
    m_format->addItem("Binary, little-endian", int(SerialFormat::BinLE));
    m_format->addItem("Binary, big-endian", int(SerialFormat::BinBE));
    m_format->addItem("Packed BCD", int(SerialFormat::Bcd));
    m_format->setCurrentIndex(m_format->findData(int(cfg.format)));

    m_start = new QLineEdit(QString::number(cfg.startValue), this);
    m_step = new QLineEdit(QString::number(cfg.step), this);

    m_currentLabel = new QLabel(QString::number(m_current), this);
    auto *resetBtn = new QPushButton("Reset to start", this);
    auto *curRow = new QHBoxLayout;
    curRow->addWidget(m_currentLabel, 1);
    curRow->addWidget(resetBtn);

    m_logPath = new QLineEdit(cfg.logPath, this);
    auto *browse = new QPushButton("Browse…", this);
    auto *logRow = new QHBoxLayout;
    logRow->addWidget(m_logPath, 1);
    logRow->addWidget(browse);

    auto *form = new QFormLayout(this);
    form->addRow(m_enabled);
    form->addRow("Address:", m_address);
    form->addRow("Width:", m_width);
    form->addRow("Format:", m_format);
    form->addRow("Start value:", m_start);
    form->addRow("Step:", m_step);
    form->addRow("Next value:", curRow);
    form->addRow("Log file (optional):", logRow);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *previewBtn = btns->addButton("Preview…", QDialogButtonBox::ActionRole);
    form->addRow(btns);

    connect(previewBtn, &QPushButton::clicked, this, [this] {
        if (m_buffer.isEmpty()) {
            HexPreviewDialog(QByteArray(), 0, 0,
                "No buffer to preview — read a chip or open a file first.", this)
                .exec();
            return;
        }
        SerializationConfig c = config();
        c.enabled = true;  // force the patch for preview regardless of the checkbox
        const QByteArray sn = c.render();
        QByteArray copy = m_buffer;
        const bool ok = patchSerial(copy, c);
        const QString cap = ok
            ? QString("Serial 0x%1 (%2 bytes) highlighted at offset 0x%3.")
                  .arg(QString::fromLatin1(sn.toHex().toUpper()))
                  .arg(sn.size()).arg(c.address, 0, 16)
            : QString("⚠ A %1-byte serial does not fit at offset 0x%2.")
                  .arg(sn.size()).arg(c.address, 0, 16);
        HexPreviewDialog(copy, ok ? c.address : 0, ok ? sn.size() : 0, cap, this).exec();
    });
    connect(resetBtn, &QPushButton::clicked, this, [this] {
        m_current = parseU64(m_start->text());
        m_currentLabel->setText(QString::number(m_current));
    });
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString p = QFileDialog::getSaveFileName(this, "Serial log file");
        if (!p.isEmpty()) m_logPath->setText(p);
    });
    connect(btns, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

SerializationConfig SerializationDialog::config() const
{
    SerializationConfig c;
    c.enabled = m_enabled->isChecked();
    c.address = static_cast<qsizetype>(parseU64(m_address->text()));
    c.width = m_width->value();
    c.format = static_cast<SerialFormat>(m_format->currentData().toInt());
    c.startValue = parseU64(m_start->text());
    c.step = parseU64(m_step->text());
    c.current = m_current;
    c.logPath = m_logPath->text().trimmed();
    return c;
}
