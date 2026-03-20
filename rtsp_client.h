#ifndef RTSP_CLIENT_H
#define RTSP_CLIENT_H

#include <string>

class RTSPClient {
public:
    explicit RTSPClient(const std::string& uri);
    ~RTSPClient();

    std::string url() const;
    void set_url(const std::string& uri);

private:
    std::string _url;
};

#endif // RTSP_CLIENT_H
