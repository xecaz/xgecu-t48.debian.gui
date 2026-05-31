// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

enum class SerialFormat { AsciiDec, AsciiHex, BinLE, BinBE, Bcd };

// Auto serial-number production config. A serial is patched into the write
// buffer (a copy) before each chip Write and advanced after success.
struct SerializationConfig {
    bool enabled = false;
    qsizetype address = 0;
    int width = 4;
    SerialFormat format = SerialFormat::BinLE;
    quint64 startValue = 0;
    quint64 step = 1;
    quint64 current = 0;  // value to write on the next Write
    QString logPath;      // optional record file

    // Render `current` to exactly `width` bytes in the configured format.
    QByteArray render() const;
    void advance() { current += step; }

    void load();         // from QSettings group "serialization/"
    void save() const;
};

// Patch cfg's rendered serial into `buffer` at cfg.address. Returns false (and
// leaves buffer untouched) if disabled or the serial doesn't fit. Free function
// so it's unit-testable without the GUI / programmer.
bool patchSerial(QByteArray &buffer, const SerializationConfig &cfg);
