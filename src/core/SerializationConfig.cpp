// SPDX-License-Identifier: GPL-3.0-or-later
#include "SerializationConfig.h"

#include <QSettings>

QByteArray SerializationConfig::render() const
{
    const int w = width > 0 ? width : 1;
    switch (format) {
    case SerialFormat::AsciiDec:
    case SerialFormat::AsciiHex: {
        QString s = (format == SerialFormat::AsciiHex)
                        ? QString::number(current, 16).toUpper()
                        : QString::number(current);
        // Zero-pad then keep the low-order `w` characters.
        s = s.rightJustified(w, '0').right(w);
        return s.toLatin1();
    }
    case SerialFormat::BinLE: {
        QByteArray out(w, '\0');
        quint64 v = current;
        for (int i = 0; i < w; ++i) { out[i] = char(v & 0xFF); v >>= 8; }
        return out;
    }
    case SerialFormat::BinBE: {
        QByteArray out(w, '\0');
        quint64 v = current;
        for (int i = 0; i < w; ++i) { out[w - 1 - i] = char(v & 0xFF); v >>= 8; }
        return out;
    }
    case SerialFormat::Bcd: {
        QByteArray out(w, '\0');
        quint64 v = current;
        for (int i = w - 1; i >= 0; --i) {
            const int lo = v % 10; v /= 10;
            const int hi = v % 10; v /= 10;
            out[i] = char((hi << 4) | lo);
        }
        return out;
    }
    }
    return {};
}

bool patchSerial(QByteArray &buffer, const SerializationConfig &cfg)
{
    if (!cfg.enabled || cfg.address < 0 || cfg.width <= 0)
        return false;
    const QByteArray sn = cfg.render();
    if (cfg.address + sn.size() > buffer.size())
        return false;  // doesn't fit — caller should warn and skip
    for (qsizetype i = 0; i < sn.size(); ++i)
        buffer[cfg.address + i] = sn.at(i);
    return true;
}

void SerializationConfig::load()
{
    QSettings s;
    s.beginGroup("serialization");
    enabled = s.value("enabled", false).toBool();
    address = s.value("address", 0).toLongLong();
    width = s.value("width", 4).toInt();
    format = static_cast<SerialFormat>(
        s.value("format", int(SerialFormat::BinLE)).toInt());
    startValue = s.value("start", 0).toULongLong();
    step = s.value("step", 1).toULongLong();
    current = s.value("current", 0).toULongLong();
    logPath = s.value("logPath").toString();
    s.endGroup();
}

void SerializationConfig::save() const
{
    QSettings s;
    s.beginGroup("serialization");
    s.setValue("enabled", enabled);
    s.setValue("address", static_cast<qlonglong>(address));
    s.setValue("width", width);
    s.setValue("format", int(format));
    s.setValue("start", startValue);
    s.setValue("step", step);
    s.setValue("current", current);
    s.setValue("logPath", logPath);
    s.endGroup();
}
