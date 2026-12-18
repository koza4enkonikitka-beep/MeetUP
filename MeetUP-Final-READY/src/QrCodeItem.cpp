#include "QrCodeItem.h"

#include <QPainter>

#include <qrcodegen.hpp>

QrCodeItem::~QrCodeItem() = default;

QrCodeItem::QrCodeItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setOpaquePainting(true);
}

void QrCodeItem::setText(const QString &text)
{
    if (m_text == text)
        return;
    m_text = text;
    regenerate();
    emit textChanged();
    update();
}

void QrCodeItem::setForeground(const QColor &color)
{
    if (m_foreground == color)
        return;
    m_foreground = color;
    emit foregroundChanged();
    update();
}

void QrCodeItem::setBackground(const QColor &color)
{
    if (m_background == color)
        return;
    m_background = color;
    emit backgroundChanged();
    update();
}

void QrCodeItem::regenerate()
{
    m_qr.reset();
    if (m_text.isEmpty())
        return;
    try {
        m_qr = std::make_unique<qrcodegen::QrCode>(qrcodegen::QrCode::encodeText(
            m_text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM));
    } catch (const std::exception &) {
        m_qr.reset();
    }
}

void QrCodeItem::paint(QPainter *painter)
{
    painter->fillRect(boundingRect(), m_background);
    if (!m_qr)
        return;

    const int modules = m_qr->getSize();
    const int quietZone = 4;
    const qreal scale = qMin(width(), height()) / (modules + quietZone * 2);
    const qreal side = scale * (modules + quietZone * 2);
    const qreal left = (width() - side) / 2.0;
    const qreal top = (height() - side) / 2.0;
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_foreground);
    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            if (m_qr->getModule(x, y)) {
                painter->drawRect(QRectF(left + (x + quietZone) * scale,
                                         top + (y + quietZone) * scale,
                                         scale + 0.05, scale + 0.05));
            }
        }
    }
}

