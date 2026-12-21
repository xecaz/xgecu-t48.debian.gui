// SPDX-License-Identifier: GPL-3.0-or-later
#include <QByteArray>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <zlib.h>

#include "core/FileFormat.h"
#include "core/SerializationConfig.h"

namespace {
QByteArray ramp(qsizetype n, int start = 0)
{
    QByteArray b;
    b.reserve(n);
    for (qsizetype i = 0; i < n; ++i) b.append(char((start + i) & 0xFF));
    return b;
}

// Synthetic XGecu update*.dat: 16-byte header (version, CRC, reserved, blocks)
// + 276-byte blocks. The CRC matches minipro's bitwise crc_32 (no final XOR).
QByteArray makeUpdateFile(quint32 versionMagic, quint32 versionLow,
                          quint32 blocks, bool corruptCrc)
{
    QByteArray file(16 + qsizetype(blocks) * 276, char(0x5A));
    const auto le32 = [&file](int off, quint32 v) {
        for (int i = 0; i < 4; ++i) file[off + i] = char((v >> (8 * i)) & 0xFF);
    };
    le32(0, versionMagic | versionLow);
    le32(12, blocks);
    const quint32 realCrc =
        quint32(::crc32(0, reinterpret_cast<const Bytef *>(file.constData()) + 16,
                        uInt(qsizetype(blocks) * 276)))
        ^ 0xFFFFFFFFu;
    le32(4, corruptCrc ? realCrc ^ 0x01 : realCrc);
    return file;
}
}  // namespace

class TestFileFormat : public QObject {
    Q_OBJECT
private slots:
    void binaryPassthrough()
    {
        const QByteArray in = QByteArray::fromHex("DEADBEEF00112233");
        FileFormat fmt;
        QString err;
        const QByteArray out = FileFormatIO::decode(in, 0x1000, 0xFF, &fmt, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(fmt, FileFormat::Binary);
        QCOMPARE(out, in);
    }

    void ihexRoundTrip()
    {
        const QByteArray blob = ramp(256);
        QTemporaryDir dir;
        const QString path = dir.filePath("a.hex");
        QString err;
        QVERIFY(FileFormatIO::encode(path, FileFormat::IntelHex, blob, &err));
        QVERIFY(err.isEmpty());

        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        FileFormat fmt;
        const QByteArray out =
            FileFormatIO::decode(f.readAll(), 0x10000, 0xFF, &fmt, &err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(fmt, FileFormat::IntelHex);
        QCOMPARE(out, blob);
    }

    void ihexRoundTripOver64k()  // exercises Extended Linear Address records
    {
        const QByteArray blob = ramp(0x12000);  // 73 728 bytes
        QTemporaryDir dir;
        const QString path = dir.filePath("big.hex");
        QString err;
        QVERIFY(FileFormatIO::encode(path, FileFormat::IntelHex, blob, &err));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        FileFormat fmt;
        const QByteArray out =
            FileFormatIO::decode(f.readAll(), 0x20000, 0xFF, &fmt, &err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(out.size(), blob.size());
        QCOMPARE(out, blob);
    }

    void srecRoundTrip()
    {
        const QByteArray blob = ramp(300, 7);
        QTemporaryDir dir;
        const QString path = dir.filePath("a.s19");
        QString err;
        QVERIFY(FileFormatIO::encode(path, FileFormat::Srec, blob, &err));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        FileFormat fmt;
        const QByteArray out =
            FileFormatIO::decode(f.readAll(), 0x10000, 0xFF, &fmt, &err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(fmt, FileFormat::Srec);
        QCOMPARE(out, blob);
    }

    void sparseHexGapsAndSegments()
    {
        // Two data records with a gap, built with correct checksums.
        auto line = [](quint16 addr, quint8 type, const QByteArray &data) {
            QByteArray rec;
            rec.append(char(data.size()));
            rec.append(char(addr >> 8));
            rec.append(char(addr & 0xFF));
            rec.append(char(type));
            rec.append(data);
            quint8 sum = 0;
            for (char c : rec) sum = quint8(sum + quint8(c));
            rec.append(char(quint8(0x100 - sum)));
            QByteArray s = ":";
            for (char c : rec)
                s += QByteArray::number(quint8(c), 16).rightJustified(2, '0').toUpper();
            return s + "\n";
        };
        QByteArray hex = line(0x0000, 0, QByteArray::fromHex("01020304"));
        hex += line(0x0010, 0, QByteArray::fromHex("AABBCCDD"));
        hex += line(0x0000, 1, QByteArray());  // EOF

        FileFormat fmt;
        QString err;
        const QByteArray flat = FileFormatIO::decode(hex, 0x100, 0xFF, &fmt, &err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(fmt, FileFormat::IntelHex);
        QCOMPARE(flat.size(), qsizetype(0x14));            // trimmed to last covered
        QCOMPARE(flat.left(4), QByteArray::fromHex("01020304"));
        QCOMPARE(quint8(flat.at(8)), quint8(0xFF));        // gap filled
        QCOMPARE(flat.mid(0x10, 4), QByteArray::fromHex("AABBCCDD"));

        QList<QPair<quint32, QByteArray>> segs;
        QVERIFY(FileFormatIO::decodeWithAddresses(hex, 0x100, &fmt, &segs, &err));
        QCOMPARE(segs.size(), 2);
        QCOMPARE(segs.at(0).first, quint32(0x0000));
        QCOMPARE(segs.at(0).second, QByteArray::fromHex("01020304"));
        QCOMPARE(segs.at(1).first, quint32(0x0010));
        QCOMPARE(segs.at(1).second, QByteArray::fromHex("AABBCCDD"));
    }

    void interleaveIdentity()
    {
        const QByteArray full = ramp(64);
        const QByteArray ev = FileFormatIO::deinterleaveEven(full);
        const QByteArray od = FileFormatIO::deinterleaveOdd(full);
        QCOMPARE(ev.size(), qsizetype(32));
        QCOMPARE(od.size(), qsizetype(32));
        QCOMPARE(FileFormatIO::interleave(ev, od), full);
    }

    void halvesIdentity()
    {
        const QByteArray full = ramp(50);
        QCOMPARE(FileFormatIO::firstHalf(full) + FileFormatIO::secondHalf(full),
                 full);
    }

    void serialRender()
    {
        SerializationConfig c;
        c.current = 0x1234;
        c.width = 2;
        c.format = SerialFormat::BinLE;
        QCOMPARE(c.render(), QByteArray::fromHex("3412"));
        c.format = SerialFormat::BinBE;
        QCOMPARE(c.render(), QByteArray::fromHex("1234"));

        c.current = 42;
        c.width = 4;
        c.format = SerialFormat::AsciiDec;
        QCOMPARE(c.render(), QByteArray("0042"));
        c.format = SerialFormat::Bcd;
        QCOMPARE(c.render(), QByteArray::fromHex("00000042"));
    }

    void serialPatch()
    {
        SerializationConfig c;
        c.enabled = true;
        c.address = 4;
        c.width = 2;
        c.format = SerialFormat::BinBE;
        c.current = 0xBEEF;
        QByteArray buf(16, char(0xFF));
        QVERIFY(patchSerial(buf, c));
        QCOMPARE(buf.mid(4, 2), QByteArray::fromHex("BEEF"));
        QCOMPARE(quint8(buf.at(3)), quint8(0xFF));  // untouched
        QCOMPARE(quint8(buf.at(6)), quint8(0xFF));

        c.address = 15;  // 2 bytes won't fit in 16-byte buffer
        QByteArray buf2(16, char(0xFF));
        QVERIFY(!patchSerial(buf2, c));
        QCOMPARE(buf2, QByteArray(16, char(0xFF)));  // untouched
    }

    void serialPersist()
    {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QCoreApplication::setOrganizationName("xgecu-gui-test");
        QCoreApplication::setApplicationName("xgecu-gui-test");
        QSettings().clear();

        SerializationConfig a;
        a.enabled = true;
        a.address = 0x20;
        a.width = 3;
        a.format = SerialFormat::Bcd;
        a.startValue = 100;
        a.step = 2;
        a.current = 108;
        a.logPath = "/tmp/sn.log";
        a.save();

        SerializationConfig b;
        b.load();
        QCOMPARE(b.enabled, true);
        QCOMPARE(b.address, qsizetype(0x20));
        QCOMPARE(b.width, 3);
        QCOMPARE(int(b.format), int(SerialFormat::Bcd));
        QCOMPARE(b.step, quint64(2));
        QCOMPARE(b.current, quint64(108));
        QCOMPARE(b.logPath, QString("/tmp/sn.log"));
    }

    void firmwareImageParse()
    {
        // Valid T48 image, version magic 0xF048 + "4.35".
        auto img = FileFormatIO::parseFirmwareImage(makeUpdateFile(0xF0480000, 0x0423, 2, false));
        QVERIFY(img.valid);
        QCOMPARE(img.modelHint, QString("T48"));
        QCOMPARE(img.versionString, QString("00.4.35"));
        QVERIFY(img.errorString.isEmpty());

        // T56 magic is recognised too.
        img = FileFormatIO::parseFirmwareImage(makeUpdateFile(0x56000000, 0x0001, 1, false));
        QVERIFY(img.valid);
        QCOMPARE(img.modelHint, QString("T56"));

        // Corrupted payload → CRC mismatch.
        img = FileFormatIO::parseFirmwareImage(makeUpdateFile(0xF0480000, 0x0423, 2, true));
        QVERIFY(!img.valid);
        QVERIFY(img.errorString.contains("CRC"));

        // Truncated file → block count no longer matches.
        img = FileFormatIO::parseFirmwareImage(makeUpdateFile(0xF0480000, 0x0423, 2, false).left(300));
        QVERIFY(!img.valid);

        // TL866II+ container (different magic) must not be misparsed.
        img = FileFormatIO::parseFirmwareImage(makeUpdateFile(0xF8CC0000, 0x0423, 2, false));
        QVERIFY(!img.valid);

        // Too small to be any update file.
        img = FileFormatIO::parseFirmwareImage(QByteArray(8, '\0'));
        QVERIFY(!img.valid);
    }
};

QTEST_GUILESS_MAIN(TestFileFormat)
#include "test_file_format.moc"
