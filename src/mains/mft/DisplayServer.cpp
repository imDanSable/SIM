#include "DisplayServer.hpp"

#ifdef _WIN32
#include <iphlpapi.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/tcp.h>
#include <unistd.h>
#endif

#include "Mft.hpp"

#include <charconv>
#include <list>

namespace mft {
namespace {

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kInvalid = INVALID_SOCKET;
constexpr int kSendFlags = 0;
void closeSocket(Socket fd)
{ closesocket(fd); }
bool wouldBlock()
{ return WSAGetLastError() == WSAEWOULDBLOCK; }
bool configureSocket(Socket fd)
{
    u_long enabled = 1;
    return ioctlsocket(fd, FIONBIO, &enabled) == 0;
}
#else
using Socket = int;
constexpr Socket kInvalid = -1;
constexpr int kSendFlags = MSG_NOSIGNAL;
void closeSocket(Socket fd)
{ close(fd); }
bool wouldBlock()
{ return errno == EAGAIN || errno == EWOULDBLOCK; }
bool configureSocket(Socket fd)
{ return fcntl(fd, F_SETFL, O_NONBLOCK) == 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) == 0; }
#endif

bool privateAddress(in_addr address)
{
    const auto value = ntohl(address.s_addr);
    return value == INADDR_LOOPBACK || value >> 24 == 10 || value >> 20 == 0xac1 ||
           value >> 16 == 0xc0a8;
}

constexpr int kMaxClients = 8;
constexpr std::size_t kMaxRequest = 4096;

struct Client {
    Socket fd;
    double deadline;
    std::string request;
    std::string pending;
    bool events = false;
    bool needsFrame = false;
    double nextPing{};

    Client(Socket socket, double now) : fd(socket), deadline(now + 5)
    {
        const int bytes = 8192;
        const int enabled = 1;
        setsockopt(fd, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&bytes), sizeof(bytes));
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enabled),
                   sizeof(enabled));
    }
    ~Client()
    { closeSocket(fd); }

    bool receive(const std::string& page, double now)
    {
        if (!pending.empty()) return now < deadline;
        if (!events && now >= deadline) return false;
        char buffer[kMaxRequest];
        const auto received = recv(fd, buffer, sizeof(buffer), 0);
        if (received < 0) return wouldBlock();
        if (events || !received || request.size() + received > kMaxRequest) return false;
        request.append(buffer, received);
        if (request.find("\r\n\r\n") == std::string::npos) return true;
        if (request.starts_with("GET / HTTP/1."))
            pending = page;
        else if (request.starts_with("GET /events HTTP/1.")) {
            events = true;
            needsFrame = true;
        }
        else
            return false;
        return true;
    }

    void publish(const std::string& frame, bool changed, double now)
    {
        needsFrame |= changed;
        if (!pending.empty()) return;
        if (needsFrame) {
            if (!request.empty()) {
                pending =
                    "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n"
                    "Cache-Control: no-store\r\n\r\n";
                request.clear();
            }
            pending += frame;
            needsFrame = false;
        }
        else if (now >= nextPing)
            pending = "event: ping\ndata: 1\n\n";
        else
            return;
        nextPing = now + 2;
        deadline = now + 5;
    }

    bool flush()
    {
        if (pending.empty()) return true;
        const auto sent = send(fd, pending.data(), pending.size(), kSendFlags);
        if (sent < 0) return wouldBlock();
        pending.erase(0, sent);
        return events || !pending.empty();
    }
};

}  // namespace

struct DisplayServer::Session {
    Socket fd = kInvalid;
    std::string ip;
    std::string requestedPort;
    unsigned port{};
    std::string page;
    std::list<Client> clients;
    double nextCheck{};
    std::string frame;

    ~Session()
    {
        if (fd != kInvalid) closeSocket(fd);
    }
};

std::vector<std::string> DisplayServer::addresses() const
{
    std::vector<std::string> choices{kLoopback};
    const auto add = [&](in_addr address) {
        char ip[INET_ADDRSTRLEN];
        if (privateAddress(address) && inet_ntop(AF_INET, &address, ip, sizeof(ip)) &&
            std::find(choices.begin(), choices.end(), ip) == choices.end())
            choices.emplace_back(ip);
    };
#ifdef _WIN32
    ULONG bytes = 0;
    if (GetIpAddrTable(nullptr, &bytes, false) == ERROR_INSUFFICIENT_BUFFER) {
        std::vector<unsigned char> data(bytes);
        auto* table = reinterpret_cast<MIB_IPADDRTABLE*>(data.data());
        if (GetIpAddrTable(table, &bytes, false) == NO_ERROR)
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                in_addr address{};
                address.s_addr = table->table[i].dwAddr;
                add(address);
            }
    }
#else
    ifaddrs* list = nullptr;
    if (!getifaddrs(&list)) {
        for (auto* item = list; item; item = item->ifa_next)
            if (item->ifa_addr && item->ifa_addr->sa_family == AF_INET)
                add(reinterpret_cast<sockaddr_in*>(item->ifa_addr)->sin_addr);
        freeifaddrs(list);
    }
#endif
    choices.emplace_back(kAllInterfaces);
    return choices;
}

DisplayServer::DisplayServer()
{
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#endif
}

DisplayServer::~DisplayServer()
{
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

std::string DisplayServer::start(const std::string& ip,
                                 const std::string& port,
                                 const std::string& page)
{
    auto server = std::make_unique<Session>();
    try {
        const auto bytes = rack::system::readFile(page);
        server->page =
            "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
            "Cache-Control: no-store\r\nConnection: close\r\n\r\n";
        server->page.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    catch (const rack::Exception&) {
        return "Cannot read display page";
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    if (inet_pton(AF_INET, ip.c_str(), &address.sin_addr) != 1 ||
        (ip != kAllInterfaces && !privateAddress(address.sin_addr)))
        return "Choose a listed host IP";
    unsigned number = kDefaultPort;
    if (!port.empty()) {
        const auto* end = port.data() + port.size();
        const auto parsed = std::from_chars(port.data(), end, number);
        if (parsed.ec != std::errc{} || parsed.ptr != end || number == 0 || number > 65535)
            return "Port must be 1–65535";
    }
    server->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->fd == kInvalid || !configureSocket(server->fd)) return "Cannot open display";
#ifndef _WIN32
    const int enabled = 1;
    setsockopt(server->fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
#endif
    for (;; ++number) {
        address.sin_port = htons(number);
        if (!bind(server->fd, reinterpret_cast<sockaddr*>(&address), sizeof(address))) break;
#ifdef _WIN32
        const bool busy = WSAGetLastError() == WSAEADDRINUSE;
#else
        const bool busy = errno == EADDRINUSE;
#endif
        if (!port.empty() || !busy || number == 65535) return "Cannot use this address and port";
    }
    if (listen(server->fd, kMaxClients)) return "Cannot open display";
    server->ip = ip;
    server->requestedPort = port;
    server->port = number;
    session_ = std::move(server);
    return {};
}

std::string DisplayServer::url(const std::string& host) const
{
    if (!session_ || host == kAllInterfaces) return {};
    const auto& ip = session_->ip == kAllInterfaces ? host : session_->ip;
    return "http://" + ip + ":" + std::to_string(session_->port);
}

void DisplayServer::stop()
{ session_.reset(); }

void DisplayServer::apply(const Mft& mapper, const std::string& page, double now)
{
    const auto& network = mapper.network;
    if (!network.enabled) {
        if (session_) stop();
        if (!error_.empty()) error_.clear();
        retryAt_ = 0;
        return;
    }
    if (session_ && (session_->ip != network.ip || session_->requestedPort != network.port)) stop();
    if (!session_ && now >= retryAt_) {
        error_ = start(network.ip, network.port, page);
        retryAt_ = error_.empty() ? 0 : now + 2;
    }
}

void DisplayServer::step(const Mft& mapper, double now)
{
    if (!session_) return;
    auto& server = *session_;
    if (now < server.nextCheck) return;
    server.nextCheck = now + .05;
    if (server.clients.size() < kMaxClients) {
        const auto fd = accept(server.fd, nullptr, nullptr);
        if (fd != kInvalid) {
            if (configureSocket(fd))
                server.clients.emplace_back(fd, now);
            else
                closeSocket(fd);
        }
    }
    server.clients.remove_if([&](Client& client) { return !client.receive(server.page, now); });
    if (std::any_of(server.clients.begin(), server.clients.end(),
                    [](const Client& client) { return client.events; })) {
        auto frame = "data: " + mapper.displayFrame() + "\n\n";
        const bool changed = frame != server.frame;
        if (changed) server.frame = std::move(frame);
        for (auto& client : server.clients)
            if (client.events) client.publish(server.frame, changed, now);
    }
    server.clients.remove_if([](Client& client) { return !client.flush(); });
}

}  // namespace mft
