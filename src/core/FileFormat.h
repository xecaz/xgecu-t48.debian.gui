// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

enum class FileFormat { Binary, IntelHex, Srec };

// Thin C++ front-end over minipro's ihex/srec parsers (linked from
// libminipro.a) plus a few pure buffer transforms. No minipro headers leak
// out of the .cpp.
namespace FileFormatIO {

// Detect the format of `fileBytes` and decode it into a flat blob. Hex/S-record
// data is laid out by address, gaps filled with `fill`, and the result trimmed
// to the last covered byte. Binary is returned verbatim (capped to `capacity`).
// `capacity` bounds how far addresses may reach. On malformed hex/S-record,
// returns an empty array and sets *err. *detected reports the winning format.
QByteArray decode(const QByteArray &fileBytes, qsizetype capacity, quint8 fill,
                  FileFormat *detected, QString *err);

// Like decode() but preserves absolute addressing: returns the covered bytes as
// contiguous (address, bytes) runs. For Binary there are no addresses, so
// `segments` is left empty and the caller should treat it as a flat blob.
bool decodeWithAddresses(const QByteArray &fileBytes, qsizetype capacity,
                         FileFormat *detected,
                         QList<QPair<quint32, QByteArray>> *segments,
                         QString *err);

// Pick a format from a path's extension (.hex → IntelHex; .s19/.s28/.s37/.srec/
// .mot → Srec; everything else → Binary).
FileFormat formatForExtension(const QString &path);

// Write `data` to `path` in the given format. Returns false + sets *err on I/O
// failure.
bool encode(const QString &path, FileFormat fmt, const QByteArray &data,
            QString *err);

// --- Pure buffer transforms (split / combine) -----------------------------
QByteArray deinterleaveEven(const QByteArray &in);  // bytes 0,2,4,…
QByteArray deinterleaveOdd(const QByteArray &in);   // bytes 1,3,5,…
QByteArray interleave(const QByteArray &even, const QByteArray &odd);  // e0,o0,e1,o1,…
QByteArray firstHalf(const QByteArray &in);
QByteArray secondHalf(const QByteArray &in);

// XGecu update*.dat firmware container (T48/T56/T76 style): a 16-byte header
// (version, CRC, reserved, block count) followed by 276-byte blocks. Used for
// pre-flight display only — the programmer re-validates before flashing.
struct FirmwareImage {
    bool valid = false;
    QString modelHint;      // "T48" / "T56" / "T76" from the version magic
    QString versionString;  // e.g. "00.4.35", only when valid
    QString errorString;    // why pre-validation failed (other formats included)
};

FirmwareImage parseFirmwareImage(const QByteArray &fileBytes);

}  // namespace FileFormatIO
