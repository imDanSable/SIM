#pragma once

#include <memory>
#include <string>
#include <vector>

class Mft;

namespace mft {

class DisplayServer {
   public:
    DisplayServer();
    static constexpr auto kLoopback = "127.0.0.1";
    static constexpr auto kAllInterfaces = "0.0.0.0";
    static constexpr unsigned kDefaultPort = 18744;
    static std::string hostLabel(const std::string& ip)
    {
        if (ip == kLoopback) return "This computer (" + ip + ")";
        if (ip == kAllInterfaces) return "All IPv4 interfaces (" + ip + ")";
        return ip;
    }
    std::vector<std::string> addresses() const;
    ~DisplayServer();
    std::string start(const std::string& ip, const std::string& port, const std::string& page);
    std::string url(const std::string& host = kLoopback) const;
    void stop();
    void apply(const Mft& mapper, const std::string& page, double now);
    const std::string& error() const
    { return error_; }
    void step(const Mft& mapper, double now);

   private:
    std::string error_;
    double retryAt_{};
    struct Session;
    std::unique_ptr<Session> session_;
};

}  // namespace mft
