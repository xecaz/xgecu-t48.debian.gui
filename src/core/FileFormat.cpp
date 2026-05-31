// SPDX-License-Identifier: GPL-3.0-or-later
#include "FileFormat.h"

#include <QFileInfo>

extern "C" {
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ihex.h"
#include "srec.h"
}

namespace {

// Run minipro's hex→srec→binary dispatch, filling a capacity-sized destination
// with `fill` in the gaps. Returns the destination (capacity-sized for
// hex/srec, file-sized for binary). On malformed hex/srec returns a null array
// and sets *err. minipro's readers walk the input with strchr(), so the buffer
// must be NUL-terminated.
QByteArray detectAndFill(const QByteArray &fileBytes, qsizetype capacity,
                         quint8 fill, FileFormat *fmt, QString *err)
{
    QByteArray fb = fileBytes;
    fb.append('\0');  // strchr safety for the C parsers

    {
        QByteArray dest(capacity, char(fill));
        size_t sz = static_cast<size_t>(capacity);
        const int r = read_hex_file(reinterpret_cast<uint8_t *>(fb.data()),
                                    reinterpret_cast<uint8_t *>(dest.data()), &sz);
        if (r == INTEL_HEX_FORMAT) { *fmt = FileFormat::IntelHex; return dest; }
        if (r != NOT_IHEX) {
            if (err) *err = "Malformed Intel HEX file.";
            return {};
        }
    }
    {
        QByteArray dest(capacity, char(fill));
        size_t sz = static_cast<size_t>(capacity);
        const int r = read_srec_file(reinterpret_cast<uint8_t *>(fb.data()),
                                     reinterpret_cast<uint8_t *>(dest.data()), &sz);
        if (r == SREC_FORMAT) { *fmt = FileFormat::Srec; return dest; }
        if (r != NOT_SREC) {
            if (err) *err = "Malformed S-record file.";
            return {};
        }
    }
    *fmt = FileFormat::Binary;
    return fileBytes.left(capacity);
}

}  // namespace

QByteArray FileFormatIO::decode(const QByteArray &fileBytes, qsizetype capacity,
                                quint8 fill, FileFormat *detected, QString *err)
{
    FileFormat fmt = FileFormat::Binary;
    if (err) err->clear();
    if (capacity <= 0) capacity = fileBytes.size();

    // Two passes with opposite fills: a byte is "covered" (written by a record)
    // iff it reads identically regardless of the fill.
    QString e1;
    const QByteArray a = detectAndFill(fileBytes, capacity, 0x00, &fmt, &e1);
    if (a.isNull() && !e1.isEmpty()) { if (err) *err = e1; return {}; }
    if (detected) *detected = fmt;
    if (fmt == FileFormat::Binary)
        return a;  // verbatim file bytes

    FileFormat fmt2 = FileFormat::Binary;
    const QByteArray b = detectAndFill(fileBytes, capacity, 0xFF, &fmt2, nullptr);

    qsizetype last = -1;
    for (qsizetype i = 0; i < a.size() && i < b.size(); ++i)
        if (a.at(i) == b.at(i)) last = i;
    if (last < 0) return {};  // nothing covered

    QByteArray out(last + 1, char(fill));
    for (qsizetype i = 0; i <= last; ++i)
        if (a.at(i) == b.at(i)) out[i] = a.at(i);
    return out;
}

bool FileFormatIO::decodeWithAddresses(const QByteArray &fileBytes,
                                       qsizetype capacity, FileFormat *detected,
                                       QList<QPair<quint32, QByteArray>> *segments,
                                       QString *err)
{
    segments->clear();
    FileFormat fmt = FileFormat::Binary;
    if (err) err->clear();
    if (capacity <= 0) capacity = fileBytes.size();

    QString e1;
    const QByteArray a = detectAndFill(fileBytes, capacity, 0x00, &fmt, &e1);
    if (a.isNull() && !e1.isEmpty()) { if (err) *err = e1; return false; }
    if (detected) *detected = fmt;
    if (fmt == FileFormat::Binary) return true;  // no addresses; caller rebases

    const QByteArray b = detectAndFill(fileBytes, capacity, 0xFF, &fmt, nullptr);

    qsizetype i = 0;
    const qsizetype n = qMin(a.size(), b.size());
    while (i < n) {
        if (a.at(i) != b.at(i)) { ++i; continue; }
        const qsizetype start = i;
        while (i < n && a.at(i) == b.at(i)) ++i;
        segments->append({static_cast<quint32>(start), a.mid(start, i - start)});
    }
    return true;
}

FileFormat FileFormatIO::formatForExtension(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "hex" || ext == "ihx" || ext == "ihex")
        return FileFormat::IntelHex;
    if (ext == "s19" || ext == "s28" || ext == "s37" || ext == "srec" ||
        ext == "mot" || ext == "s")
        return FileFormat::Srec;
    return FileFormat::Binary;
}

bool FileFormatIO::encode(const QString &path, FileFormat fmt,
                          const QByteArray &data, QString *err)
{
    FILE *f = fopen(path.toLocal8Bit().constData(), "wb");
    if (!f) {
        if (err) *err = "Cannot open file for writing.";
        return false;
    }
    QByteArray buf = data;  // C writers take non-const uint8_t*
    int r = 0;
    switch (fmt) {
    case FileFormat::IntelHex:
        r = write_hex_file(f, reinterpret_cast<uint8_t *>(buf.data()), 0,
                           static_cast<size_t>(buf.size()), 1);
        break;
    case FileFormat::Srec:
        r = write_srec_file(f, reinterpret_cast<uint8_t *>(buf.data()), 0,
                            static_cast<size_t>(buf.size()), 1);
        break;
    case FileFormat::Binary:
        if (fwrite(buf.constData(), 1, static_cast<size_t>(buf.size()), f) !=
            static_cast<size_t>(buf.size()))
            r = 1;
        break;
    }
    fclose(f);
    if (r) {
        if (err) *err = "Failed to write file.";
        return false;
    }
    return true;
}

QByteArray FileFormatIO::deinterleaveEven(const QByteArray &in)
{
    QByteArray out;
    out.reserve((in.size() + 1) / 2);
    for (qsizetype i = 0; i < in.size(); i += 2) out.append(in.at(i));
    return out;
}

QByteArray FileFormatIO::deinterleaveOdd(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size() / 2);
    for (qsizetype i = 1; i < in.size(); i += 2) out.append(in.at(i));
    return out;
}

QByteArray FileFormatIO::interleave(const QByteArray &even, const QByteArray &odd)
{
    const qsizetype n = qMax(even.size(), odd.size());
    QByteArray out;
    out.reserve(n * 2);
    for (qsizetype i = 0; i < n; ++i) {
        out.append(i < even.size() ? even.at(i) : char(0xFF));
        out.append(i < odd.size() ? odd.at(i) : char(0xFF));
    }
    return out;
}

QByteArray FileFormatIO::firstHalf(const QByteArray &in)
{
    return in.left((in.size() + 1) / 2);
}

QByteArray FileFormatIO::secondHalf(const QByteArray &in)
{
    return in.mid((in.size() + 1) / 2);
}
