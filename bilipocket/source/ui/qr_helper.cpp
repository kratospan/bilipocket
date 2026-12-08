#include "view/qr_image.hpp"
#include "ui/qr_helper.hpp"

namespace bp {

brls::View* qrCreate(float size) {
    auto* q = new QRImage();
    q->setWidth(size);
    q->setHeight(size);
    q->setQRMainColor(nvgRGB(0x00, 0x00, 0x00));
    q->setQRBackgroundColor(nvgRGB(0xFF, 0xFF, 0xFF));
    return q;
}

void qrSet(brls::View* view, const std::string& content) {
    if (auto* q = dynamic_cast<QRImage*>(view)) q->setImageFromQRContent(content);
}

}  // namespace bp
