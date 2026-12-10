#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QVideoFrame>
#include <QVideoSink>

class QrScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVideoSink *videoSink READ videoSink CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
public:
    explicit QrScanner(QObject *parent = nullptr);
    QVideoSink *videoSink() const { return m_sink; }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

signals:
    void enabledChanged();
    void codeScanned(const QString &payload);

private:
    void processFrame(const QVideoFrame &frame);
    QVideoSink *m_sink;
    bool m_enabled = false;
    bool m_processing = false;
    QElapsedTimer m_throttle;
};
