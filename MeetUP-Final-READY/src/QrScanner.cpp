#include "QrScanner.h"

#include <QImage>

#include <BarcodeFormat.h>
#include <DecodeHints.h>
#include <ImageView.h>
#include <ReadBarcode.h>
#include <TextUtfEncoding.h>

QrScanner::QrScanner(QObject *parent)
    : QObject(parent)
{
    m_throttle.start();
}

void QrScanner::setVideoSink(QVideoSink *sink)
{
    if (m_sink == sink)
        return;
    if (m_sink)
        disconnect(m_sink, &QVideoSink::videoFrameChanged, this, &QrScanner::processFrame);
    m_sink = sink;
    if (m_sink)
        connect(m_sink, &QVideoSink::videoFrameChanged, this, &QrScanner::processFrame);
    emit videoSinkChanged();
}

void QrScanner::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    emit enabledChanged();
}

void QrScanner::processFrame(const QVideoFrame &frame)
{
    if (!m_enabled || m_processing || !frame.isValid() || m_throttle.elapsed() < 250)
        return;
    m_processing = true;
    m_throttle.restart();

    QImage image = frame.toImage();
    if (!image.isNull()) {
        image = image.convertToFormat(QImage::Format_Grayscale8);
        ZXing::ImageView view(image.constBits(), image.width(), image.height(),
                              ZXing::ImageFormat::Lum,
                              static_cast<int>(image.bytesPerLine()));
        ZXing::DecodeHints hints;
        hints.setFormats(ZXing::BarcodeFormat::QRCode);
        hints.setTryHarder(true);
        hints.setTryRotate(true);
        const auto result = ZXing::ReadBarcode(view, hints);
        if (result.isValid()) {
            const std::string text = result.text();
            emit codeScanned(QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())));
        }
    }
    m_processing = false;
}

