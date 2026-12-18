#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

#include <memory>

namespace qrcodegen { class QrCode; }

class QrCodeItem : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QColor foreground READ foreground WRITE setForeground NOTIFY foregroundChanged)
    Q_PROPERTY(QColor background READ background WRITE setBackground NOTIFY backgroundChanged)
public:
    explicit QrCodeItem(QQuickItem *parent = nullptr);
    ~QrCodeItem() override;

    QString text() const { return m_text; }
    void setText(const QString &text);
    QColor foreground() const { return m_foreground; }
    void setForeground(const QColor &color);
    QColor background() const { return m_background; }
    void setBackground(const QColor &color);
    void paint(QPainter *painter) override;

signals:
    void textChanged();
    void foregroundChanged();
    void backgroundChanged();

private:
    void regenerate();
    QString m_text;
    QColor m_foreground = QColor(QStringLiteral("#111827"));
    QColor m_background = QColor(QStringLiteral("#FFFFFF"));
    std::unique_ptr<qrcodegen::QrCode> m_qr;
};

