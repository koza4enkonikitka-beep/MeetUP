#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QVideoFrame>
#include <QVideoSink>

class QrScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVideoSink *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
public:
    explicit QrScanner(QObject *parent = nullptr);
    QVideoSink *videoSink() const { return m_sink; }
    void setVideoSink(QVideoSink *sink);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

signals:
    void videoSinkChanged();
    void enabledChanged();
    void codeScanned(const QString &payload);

private:
    void processFrame(const QVideoFrame &frame);
    QPointer<QVideoSink> m_sink;
    bool m_enabled = false;
    bool m_processing = false;
    QElapsedTimer m_throttle;
};

