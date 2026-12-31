#ifndef ROOMS_NET_HPP
#define ROOMS_NET_HPP

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#ifndef __EMSCRIPTEN__
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

constexpr uint16_t kDefaultOnlinePort = 7777;

enum class NetMessageType : uint8_t {
    Snapshot = 1,
    Action = 2
};

enum class NetAction : uint8_t {
    Up = 0,
    Down = 1,
    Left = 2,
    Right = 3,
    Rotate = 4
};

struct NetVec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct NetRoomState {
    uint8_t color = 0;          // base room color 0..6
    uint8_t doors = 0;          // base door mask N,E,S,W
    uint8_t steps = 0;          // current rotation steps 0..3
    uint8_t bonusAndStar = 0;   // bits 0..1: bonus, 0x80: has star
    int8_t colorOverride = -1;  // -1 or 0..6 (X bonus)
    uint16_t turns = 0;         // absolute rotation count (monotonic)
};

struct OnlineSnapshot {
    uint32_t roundId = 0;
    uint8_t size = 5;
    uint8_t difficulty = 0;
    uint8_t mode = 2;
    uint8_t control = 0;
    uint8_t p1ColorIndex = 6;
    uint8_t p2ColorIndex = 5;
    uint8_t won = 0;
    uint8_t lost = 0;
    uint8_t timeUp = 0;
    uint8_t winner = 0;
    uint8_t p1Alive = 1;
    uint8_t p2Alive = 1;
    float elapsedTime = 0.0f;
    float timeLeft = 0.0f;
    float timeAttackDuration = 0.0f;
    uint8_t openBonusActive = 0;
    float openBonusTime = 0.0f;
    uint8_t colorBonusActive = 0;
    float colorBonusTime = 0.0f;
    NetVec2 p1;
    NetVec2 p2;
    std::vector<NetVec2> minotaurs;
    std::vector<NetRoomState> rooms;
};

namespace netproto {

struct ByteWriter {
    std::vector<uint8_t> data;

    void u8(uint8_t value) { data.push_back(value); }
    void i8(int8_t value) { data.push_back(static_cast<uint8_t>(value)); }
    void u16(uint16_t value) {
        data.push_back(static_cast<uint8_t>(value & 0xFF));
        data.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    }
    void u32(uint32_t value) {
        data.push_back(static_cast<uint8_t>(value & 0xFF));
        data.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
        data.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
        data.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
    }
    void f32(float value) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }
};

struct ByteReader {
    const uint8_t *data = nullptr;
    size_t size = 0;
    size_t offset = 0;

    bool u8(uint8_t &value) {
        if (offset + 1 > size) return false;
        value = data[offset++];
        return true;
    }
    bool i8(int8_t &value) {
        uint8_t raw = 0;
        if (!u8(raw)) return false;
        value = static_cast<int8_t>(raw);
        return true;
    }
    bool u16(uint16_t &value) {
        if (offset + 2 > size) return false;
        value = static_cast<uint16_t>(data[offset]) |
                static_cast<uint16_t>(data[offset + 1]) << 8;
        offset += 2;
        return true;
    }
    bool u32(uint32_t &value) {
        if (offset + 4 > size) return false;
        value = static_cast<uint32_t>(data[offset]) |
                (static_cast<uint32_t>(data[offset + 1]) << 8) |
                (static_cast<uint32_t>(data[offset + 2]) << 16) |
                (static_cast<uint32_t>(data[offset + 3]) << 24);
        offset += 4;
        return true;
    }
    bool f32(float &value) {
        uint32_t bits = 0;
        if (!u32(bits)) return false;
        std::memcpy(&value, &bits, sizeof(value));
        return true;
    }
};

inline std::vector<uint8_t> SerializeSnapshot(const OnlineSnapshot &s) {
    ByteWriter w;
    w.data.reserve(128 + s.rooms.size() * 5 + s.minotaurs.size() * 8);
    w.u8(2); // protocol version
    w.u32(s.roundId);
    w.u8(s.size);
    w.u8(s.difficulty);
    w.u8(s.mode);
    w.u8(s.control);
    w.u8(s.p1ColorIndex);
    w.u8(s.p2ColorIndex);
    w.u8(s.won);
    w.u8(s.lost);
    w.u8(s.timeUp);
    w.u8(s.winner);
    w.u8(s.p1Alive);
    w.u8(s.p2Alive);
    w.f32(s.elapsedTime);
    w.f32(s.timeLeft);
    w.f32(s.timeAttackDuration);
    w.u8(s.openBonusActive);
    w.f32(s.openBonusTime);
    w.u8(s.colorBonusActive);
    w.f32(s.colorBonusTime);
    w.f32(s.p1.x);
    w.f32(s.p1.y);
    w.f32(s.p2.x);
    w.f32(s.p2.y);
    w.u8(static_cast<uint8_t>(std::min<size_t>(s.rooms.size(), 255)));
    for (size_t i = 0; i < s.rooms.size() && i < 255; i++) {
        const NetRoomState &r = s.rooms[i];
        w.u8(r.color);
        w.u8(r.doors);
        w.u8(r.steps);
        w.u8(r.bonusAndStar);
        w.i8(r.colorOverride);
        w.u16(r.turns);
    }
    const size_t minotaurCount = std::min<size_t>(s.minotaurs.size(), 32);
    w.u8(static_cast<uint8_t>(minotaurCount));
    for (size_t i = 0; i < minotaurCount; i++) {
        w.f32(s.minotaurs[i].x);
        w.f32(s.minotaurs[i].y);
    }
    return w.data;
}

inline bool DeserializeSnapshot(const uint8_t *data, size_t size, OnlineSnapshot &s) {
    ByteReader r{ data, size, 0 };
    uint8_t version = 0;
    if (!r.u8(version) || version != 2) return false;
    if (!r.u32(s.roundId)) return false;
    if (!r.u8(s.size) || s.size < 3 || s.size > 10) return false;
    if (!r.u8(s.difficulty) || s.difficulty > 2) return false;
    if (!r.u8(s.mode) || s.mode > 2) return false;
    if (!r.u8(s.control) || s.control > 1) return false;
    if (!r.u8(s.p1ColorIndex) || s.p1ColorIndex > 6) return false;
    if (!r.u8(s.p2ColorIndex) || s.p2ColorIndex > 6) return false;
    if (!r.u8(s.won) || !r.u8(s.lost) || !r.u8(s.timeUp) || !r.u8(s.winner)) return false;
    if (!r.u8(s.p1Alive) || !r.u8(s.p2Alive)) return false;
    if (!r.f32(s.elapsedTime) || !r.f32(s.timeLeft) || !r.f32(s.timeAttackDuration)) return false;
    if (!r.u8(s.openBonusActive) || !r.f32(s.openBonusTime)) return false;
    if (!r.u8(s.colorBonusActive) || !r.f32(s.colorBonusTime)) return false;
    if (!r.f32(s.p1.x) || !r.f32(s.p1.y) || !r.f32(s.p2.x) || !r.f32(s.p2.y)) return false;

    uint8_t roomCount = 0;
    if (!r.u8(roomCount)) return false;
    if (roomCount != s.size * s.size) return false;
    s.rooms.assign(roomCount, NetRoomState{});
    for (uint8_t i = 0; i < roomCount; i++) {
        NetRoomState &room = s.rooms[i];
        if (!r.u8(room.color) || room.color > 6) return false;
        if (!r.u8(room.doors) || room.doors > 0xF) return false;
        if (!r.u8(room.steps) || room.steps > 3) return false;
        if (!r.u8(room.bonusAndStar)) return false;
        if ((room.bonusAndStar & 0x7F) > 2) return false;
        if (!r.i8(room.colorOverride)) return false;
        if (room.colorOverride < -1 || room.colorOverride > 6) return false;
        if (!r.u16(room.turns)) return false;
    }

    uint8_t minotaurCount = 0;
    if (!r.u8(minotaurCount) || minotaurCount > 32) return false;
    s.minotaurs.assign(minotaurCount, NetVec2{});
    for (uint8_t i = 0; i < minotaurCount; i++) {
        if (!r.f32(s.minotaurs[i].x) || !r.f32(s.minotaurs[i].y)) return false;
    }
    return r.offset == r.size;
}

} // namespace netproto

inline std::vector<std::string> GetLocalIPv4Addresses() {
    std::vector<std::string> result;
#ifndef __EMSCRIPTEN__
    ifaddrs *ifaddr = nullptr;
    if (getifaddrs(&ifaddr) != 0) return result;
    for (ifaddrs *ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if ((ifa->ifa_flags & IFF_UP) == 0 || (ifa->ifa_flags & IFF_LOOPBACK) != 0) continue;
        char host[NI_MAXHOST] = {};
        if (getnameinfo(ifa->ifa_addr, sizeof(sockaddr_in), host, sizeof(host),
                        nullptr, 0, NI_NUMERICHOST) == 0) {
            result.emplace_back(host);
        }
    }
    freeifaddrs(ifaddr);
#endif
    return result;
}

// Small non-blocking TCP peer with length-prefixed binary frames.
// WebSockets also run over TCP; this game has little traffic and needs
// reliable delivery of room rotations/state, so plain TCP is a good fit.
class NetPeer {
public:
#ifdef __EMSCRIPTEN__
    NetPeer() = default;
    ~NetPeer() = default;
    NetPeer(const NetPeer &) = delete;
    NetPeer &operator=(const NetPeer &) = delete;

    bool Listen(uint16_t) {
        error_ = true;
        errorMessage_ = "Online multiplayer is not available in the web build.";
        return false;
    }

    bool StartConnect(const std::string &, uint16_t) {
        return Listen(0);
    }

    void Poll() {}
    bool IsConnected() const { return false; }
    bool IsConnecting() const { return false; }
    bool IsListening() const { return false; }
    bool HasError() const { return error_; }
    const std::string &GetError() const { return errorMessage_; }
    void Send(uint8_t, const std::vector<uint8_t> &) {}
    void Send(uint8_t, const uint8_t *, size_t) {}
    bool PopMessage(uint8_t &, std::vector<uint8_t> &) { return false; }

    void Close() {
        error_ = false;
        errorMessage_.clear();
    }

private:
    bool error_ = false;
    std::string errorMessage_;
#else
    NetPeer() = default;
    ~NetPeer() { Close(); }
    NetPeer(const NetPeer &) = delete;
    NetPeer &operator=(const NetPeer &) = delete;

    bool Listen(uint16_t port) {
        Close();
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            Fail(std::string("Socket error: ") + std::strerror(errno));
            return false;
        }
        SetNonBlocking(fd);
        SetNoSigPipe(fd);
        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(port);
        if (::bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0) {
            Fail(std::string("Cannot bind port ") + std::to_string(port) + ": " + std::strerror(errno));
            ::close(fd);
            return false;
        }
        if (::listen(fd, 1) < 0) {
            Fail(std::string("Listen failed: ") + std::strerror(errno));
            ::close(fd);
            return false;
        }
        listenFd_ = fd;
        return true;
    }

    bool StartConnect(const std::string &host, uint16_t port) {
        Close();
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo *result = nullptr;
        const std::string portText = std::to_string(port);
        const int rc = getaddrinfo(host.c_str(), portText.c_str(), &hints, &result);
        if (rc != 0 || result == nullptr) {
            Fail(std::string("Cannot resolve host: ") + gai_strerror(rc));
            return false;
        }

        int lastErrno = ECONNREFUSED;
        bool started = false;
        for (addrinfo *ai = result; ai != nullptr; ai = ai->ai_next) {
            int fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
            if (fd < 0) {
                lastErrno = errno;
                continue;
            }
            SetNonBlocking(fd);
            SetNoSigPipe(fd);
            const int cr = ::connect(fd, ai->ai_addr, ai->ai_addrlen);
            if (cr == 0) {
                fd_ = fd;
                connected_ = true;
                connecting_ = false;
                started = true;
                break;
            }
            if (errno == EINPROGRESS) {
                fd_ = fd;
                connecting_ = true;
                started = true;
                break;
            }
            lastErrno = errno;
            ::close(fd);
        }
        freeaddrinfo(result);
        if (!started) {
            Fail(std::string("Connection failed: ") + std::strerror(lastErrno));
            return false;
        }
        return true;
    }

    void Poll() {
        if (connecting_) {
            pollfd pfd{ fd_, POLLOUT, 0 };
            const int pr = ::poll(&pfd, 1, 0);
            if (pr < 0) {
                if (errno == EINTR) return;
                Fail(std::string("Connection failed: ") + std::strerror(errno));
                return;
            }
            if (pr == 0) return;
            int soError = 0;
            socklen_t len = sizeof(soError);
            if (getsockopt(fd_, SOL_SOCKET, SO_ERROR, &soError, &len) < 0) {
                Fail(std::string("Connection failed: ") + std::strerror(errno));
                return;
            }
            if (soError != 0) {
                Fail(std::string("Connection failed: ") + std::strerror(soError));
                return;
            }
            connecting_ = false;
            connected_ = true;
            inBuf_.clear();
            outBuf_.clear();
            outOffset_ = 0;
        }

        if (listenFd_ >= 0 && !connected_) {
            sockaddr_in clientAddress{};
            socklen_t len = sizeof(clientAddress);
            const int clientFd = ::accept(listenFd_, reinterpret_cast<sockaddr *>(&clientAddress), &len);
            if (clientFd >= 0) {
                ::close(listenFd_);
                listenFd_ = -1;
                SetNonBlocking(clientFd);
                SetNoSigPipe(clientFd);
                fd_ = clientFd;
                connected_ = true;
                inBuf_.clear();
                outBuf_.clear();
                outOffset_ = 0;
                messages_.clear();
            } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                Fail(std::string("Accept failed: ") + std::strerror(errno));
                return;
            }
        }

        if (!connected_ || fd_ < 0) return;
        FlushOut();
        if (!connected_ || error_) return;
        ReadIn();
        if (!connected_ || error_) return;
        ParseFrames();
    }

    bool IsConnected() const { return connected_; }
    bool IsConnecting() const { return connecting_; }
    bool IsListening() const { return listenFd_ >= 0; }
    bool HasError() const { return error_; }
    const std::string &GetError() const { return errorMessage_; }

    void Send(uint8_t type, const std::vector<uint8_t> &payload) {
        Send(type, payload.data(), payload.size());
    }

    void Send(uint8_t type, const uint8_t *payload, size_t payloadSize) {
        if (!connected_ || fd_ < 0) return;
        const uint32_t frameLength = static_cast<uint32_t>(1 + payloadSize);
        const size_t oldSize = outBuf_.size();
        outBuf_.resize(oldSize + 4);
        outBuf_[oldSize + 0] = static_cast<uint8_t>(frameLength & 0xFF);
        outBuf_[oldSize + 1] = static_cast<uint8_t>((frameLength >> 8) & 0xFF);
        outBuf_[oldSize + 2] = static_cast<uint8_t>((frameLength >> 16) & 0xFF);
        outBuf_[oldSize + 3] = static_cast<uint8_t>((frameLength >> 24) & 0xFF);
        outBuf_.push_back(type);
        if (payloadSize > 0 && payload != nullptr) {
            outBuf_.insert(outBuf_.end(), payload, payload + payloadSize);
        }
        FlushOut();
    }

    bool PopMessage(uint8_t &type, std::vector<uint8_t> &payload) {
        if (messages_.empty()) return false;
        type = messages_.front().type;
        payload = std::move(messages_.front().payload);
        messages_.pop_front();
        return true;
    }

    void Close() {
        CloseSockets();
        inBuf_.clear();
        outBuf_.clear();
        outOffset_ = 0;
        messages_.clear();
        error_ = false;
        errorMessage_.clear();
    }

private:
    struct Message {
        uint8_t type = 0;
        std::vector<uint8_t> payload;
    };

    static void SetNonBlocking(int fd) {
        const int flags = fcntl(fd, F_GETFL, 0);
        if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }

    static void SetNoSigPipe(int fd) {
#ifdef SO_NOSIGPIPE
        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));
#else
        (void)fd;
#endif
    }

    void CloseSockets() {
        if (listenFd_ >= 0) {
            ::close(listenFd_);
            listenFd_ = -1;
        }
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
        connected_ = false;
        connecting_ = false;
    }

    void Fail(const std::string &message) {
        CloseSockets();
        inBuf_.clear();
        outBuf_.clear();
        outOffset_ = 0;
        error_ = true;
        errorMessage_ = message;
    }

    void FlushOut() {
        if (!connected_ || fd_ < 0) return;
        while (outOffset_ < outBuf_.size()) {
            const ssize_t sent = ::send(fd_, outBuf_.data() + outOffset_,
                                        outBuf_.size() - outOffset_, 0);
            if (sent > 0) {
                outOffset_ += static_cast<size_t>(sent);
            } else if (sent < 0 && errno == EINTR) {
                continue;
            } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                break;
            } else {
                Fail(std::string("Connection lost: ") + std::strerror(errno));
                return;
            }
        }
        if (outOffset_ >= outBuf_.size()) {
            outBuf_.clear();
            outOffset_ = 0;
        } else if (outOffset_ > 8192) {
            outBuf_.erase(outBuf_.begin(), outBuf_.begin() + static_cast<long>(outOffset_));
            outOffset_ = 0;
        }
    }

    void ReadIn() {
        char buffer[8192];
        while (true) {
            const ssize_t received = ::recv(fd_, buffer, sizeof(buffer), 0);
            if (received > 0) {
                inBuf_.insert(inBuf_.end(), buffer, buffer + received);
                if (inBuf_.size() > (2u * 1024u * 1024u)) {
                    Fail("Protocol error: oversized stream");
                    return;
                }
            } else if (received == 0) {
                Fail("Connection closed");
                return;
            } else {
                if (errno == EINTR) continue;
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                Fail(std::string("Connection lost: ") + std::strerror(errno));
                return;
            }
        }
    }

    void ParseFrames() {
        while (inBuf_.size() >= 4) {
            const uint32_t frameLength = static_cast<uint32_t>(inBuf_[0]) |
                                         (static_cast<uint32_t>(inBuf_[1]) << 8) |
                                         (static_cast<uint32_t>(inBuf_[2]) << 16) |
                                         (static_cast<uint32_t>(inBuf_[3]) << 24);
            if (frameLength < 1 || frameLength > (1024u * 1024u)) {
                Fail("Protocol error: invalid frame length");
                return;
            }
            if (inBuf_.size() < 4u + frameLength) break;
            Message message;
            message.type = inBuf_[4];
            message.payload.assign(inBuf_.begin() + 5,
                                   inBuf_.begin() + 4 + static_cast<long>(frameLength));
            messages_.push_back(std::move(message));
            inBuf_.erase(inBuf_.begin(), inBuf_.begin() + 4 + static_cast<long>(frameLength));
        }
    }

    int listenFd_ = -1;
    int fd_ = -1;
    bool connected_ = false;
    bool connecting_ = false;
    bool error_ = false;
    std::string errorMessage_;
    std::vector<uint8_t> inBuf_;
    std::vector<uint8_t> outBuf_;
    size_t outOffset_ = 0;
    std::deque<Message> messages_;
#endif // __EMSCRIPTEN__
};

#endif // ROOMS_NET_HPP
