// SPDX-License-Identifier: GPL-3.0-or-later
#include "HexPreviewDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

#include "HexView.h"
#include "core/BufferModel.h"

HexPreviewDialog::HexPreviewDialog(const QByteArray &data,
                                   qsizetype highlightStart,
                                   qsizetype highlightLen,
                                   const QString &caption, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Buffer preview");
    resize(640, 480);

    auto *layout = new QVBoxLayout(this);
    if (!caption.isEmpty()) {
        auto *label = new QLabel(caption, this);
        label->setWordWrap(true);
        layout->addWidget(label);
    }

    m_model = new BufferModel(this);
    m_model->setData(data);
    m_view = new HexView(this);
    m_view->setReadOnly(true);
    m_view->setModel(m_model);
    layout->addWidget(m_view, 1);

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(btns, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(btns);

    if (highlightLen > 0)
        m_view->selectRange(highlightStart, highlightLen);  // highlights + scrolls
}
