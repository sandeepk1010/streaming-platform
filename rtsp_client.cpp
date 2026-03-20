#include "rtsp_client.h"

RTSPClient::RTSPClient(const std::string& uri) : _url(uri) {}
RTSPClient::~RTSPClient() = default;

std::string RTSPClient::url() const {
    return _url;
}

void RTSPClient::set_url(const std::string& uri) {
    _url = uri;
}
