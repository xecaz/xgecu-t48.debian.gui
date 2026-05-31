// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDialog>

class BufferModel;
class HexView;

// Read-only popout that renders a byte buffer in a hex view, with an optional
// range highlighted (used to preview where a serial number lands in the image).
class HexPreviewDialog : public QDialog {
    Q_OBJECT
public:
    HexPreviewDialog(const QByteArray &data, qsizetype highlightStart,
                     qsizetype highlightLen, const QString &caption,
                     QWidget *parent = nullptr);

private:
    BufferModel *m_model = nullptr;
    HexView *m_view = nullptr;
};
