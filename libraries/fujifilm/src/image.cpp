
#include "fujifilm/image.hpp"


namespace fujifilm {

    std::string Image::extension(
    ) const
    {
        switch (info.format & 0x00FF) {
            case XSDK_IMAGEFORMAT_RAW:
                return ".RAF";
            case XSDK_IMAGEFORMAT_JPEG:
            case XSDK_IMAGEFORMAT_LIVE:
                return ".JPG";
            case XSDK_IMAGEFORMAT_HEIF:
                return ".HEIF";
            default:
                return "";
        }
    }

} // namespace fujifilm
