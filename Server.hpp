
#pragma once 
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <functional>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <climits>
#include <cerrno>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
inline void close_socket(socket_t s) { closesocket(s); }
inline int last_socket_error() { return WSAGetLastError(); }
#pragma comment(lib,"Ws2_32.lib")
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <signal.h>
using socket_t = int;
constexpr socket_t INVALID_SOCKET_VALUE = -1;
inline void close_socket(socket_t s) { ::close(s); }
inline int last_socket_error() { return errno; }
#endif

// ================= SAFE QUEUE =================
template<class T>
class SafeQueue {
public:
    void push(T item) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push(std::move(item));
        }
        cv_.notify_one();
    }

    bool pop(T& item) {
        std::unique_lock<std::mutex> lock(mutex_);

        cv_.wait(lock, [this] {
            return stopped_ || !queue_.empty();
            });

        if (queue_.empty())
            return false;

        item = std::move(queue_.front());
        queue_.pop();
        return true;
    }

    void shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
        }
        cv_.notify_all();
    }

private:
    std::queue<T> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stopped_ = false;
};

// ================= THREAD POOL =================
class ThreadPool {
public:
    explicit ThreadPool(std::size_t count) {
        if (count == 0)
            count = 1;

        for (std::size_t i = 0; i < count; ++i) {
            workers_.emplace_back([this] {
                std::function<void()> job;

                while (jobs_.pop(job)) {
                    try {
                        job();
                    }
                    catch (const std::exception& e) {
                        std::cerr << "Worker error: "
                            << e.what() << '\n';
                    }
                    catch (...) {
                        std::cerr << "Unknown worker error\n";
                    }
                }
                });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void submit(std::function<void()> job) {
        jobs_.push(std::move(job));
    }

    ~ThreadPool() {
        jobs_.shutdown();

        for (auto& worker : workers_) {
            if (worker.joinable())
                worker.join();
        }
    }

private:
    SafeQueue<std::function<void()>> jobs_;
    std::vector<std::thread> workers_;
};

// ================= SOCKET HELPERS =================
bool send_all(socket_t s, const std::string& data) {
    std::size_t sent = 0;

    while (sent < data.size()) {
#ifdef _WIN32
        int n = ::send(
            s,
            data.data() + sent,
            static_cast<int>(
                std::min<std::size_t>(
                    data.size() - sent, INT_MAX)),
            0);
#else
        ssize_t n = ::send(
            s,
            data.data() + sent,
            data.size() - sent,
            0);
#endif

        if (n <= 0)
            return false;

        sent += static_cast<std::size_t>(n);
    }

    return true;
}

// ================= HTML FILE READER =================
std::string read_file(
    const std::filesystem::path& path) {

    std::ifstream file(path, std::ios::binary);

    if (!file)
        return {};

    std::ostringstream content;
    content << file.rdbuf();

    return content.str();
}

// ================= MIME TYPE =================
std::string mime_type(
    const std::filesystem::path& path) {

    auto ext = path.extension().string();

    std::transform(
        ext.begin(), ext.end(), ext.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });

    if (ext == ".html" || ext == ".htm")
        return "text/html; charset=utf-8";

    if (ext == ".css")
        return "text/css; charset=utf-8";

    if (ext == ".js")
        return "application/javascript; charset=utf-8";

    if (ext == ".json")
        return "application/json";

    if (ext == ".png")
        return "image/png";

    if (ext == ".jpg" || ext == ".jpeg")
        return "image/jpeg";

    if (ext == ".svg")
        return "image/svg+xml";

    return "application/octet-stream";
}

// ================= HTTP RESPONSE =================
std::string http_response(
    int status,
    const std::string& reason,
    const std::string& body,
    const std::string& content_type) {

    std::ostringstream out;

    out << "HTTP/1.1 " << status << ' '
        << reason << "\r\n";

    out << "Content-Type: "
        << content_type << "\r\n";

    out << "Content-Length: "
        << body.size() << "\r\n";

    out << "Connection: close\r\n";
    out << "X-Content-Type-Options: nosniff\r\n";
    out << "X-Frame-Options: DENY\r\n";
    out << "\r\n";

    out << body;

    return out.str();
}

// ================= URL DECODING =================
std::string url_decode_path(std::string path) {
    std::string result;

    for (std::size_t i = 0; i < path.size(); ++i) {
        if (path[i] == '%') {
            if (i + 2 >= path.size())
                return {};

            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9')
                    return c - '0';
                if (c >= 'a' && c <= 'f')
                    return c - 'a' + 10;
                if (c >= 'A' && c <= 'F')
                    return c - 'A' + 10;
                return -1;
                };

            int a = hex(path[i + 1]);
            int b = hex(path[i + 2]);

            if (a < 0 || b < 0)
                return {};

            char ch = static_cast<char>((a << 4) | b);

            if (ch == '\0')
                return {};

            result.push_back(ch);
            i += 2;
        }
        else {
            result.push_back(path[i]);
        }
    }

    return result;
}

// ================= CLIENT HANDLER =================
void handle_client(socket_t client) {
    std::string request;
    char buffer[4096];

    // Read HTTP headers, maximum 16 KB
    while (request.find("\r\n\r\n") == std::string::npos
        && request.size() < 16 * 1024) {

#ifdef _WIN32
        int n = recv(client, buffer, sizeof(buffer), 0);
#else
        ssize_t n = recv(client, buffer, sizeof(buffer), 0);
#endif

        if (n <= 0) {
            close_socket(client);
            return;
        }

        request.append(
            buffer,
            static_cast<std::size_t>(n));
    }

    std::istringstream in(request);

    std::string method;
    std::string target;
    std::string version;

    in >> method >> target >> version;

    // GET only
    if (method != "GET") {
        send_all(client, http_response(
            405, "Method Not Allowed",
            "<h1>405 Method Not Allowed</h1>",
            "text/html; charset=utf-8"));

        close_socket(client);
        return;
    }

    // Remove query string
    auto query = target.find('?');

    if (query != std::string::npos)
        target.resize(query);

    target = url_decode_path(target);

    if (target.empty() || target[0] != '/') {
        send_all(client, http_response(
            400, "Bad Request",
            "<h1>400 Bad Request</h1>",
            "text/html; charset=utf-8"));

        close_socket(client);
        return;
    }

    if (target == "/")
        target = "/index.html";

    // Root public directory
    auto root =
        std::filesystem::weakly_canonical("public");

    // Resolve requested path
    auto requested =
        std::filesystem::weakly_canonical(
            root / target.substr(1));

    auto rootStr = root.generic_string();
    auto fileStr = requested.generic_string();

    // Basic directory traversal protection
    if (fileStr.compare(0, rootStr.size(), rootStr) != 0
        || (fileStr.size() > rootStr.size()
            && fileStr[rootStr.size()] != '/')) {

        send_all(client, http_response(
            403, "Forbidden",
            "<h1>403 Forbidden</h1>",
            "text/html; charset=utf-8"));

        close_socket(client);
        return;
    }

    // Check file
    if (!std::filesystem::is_regular_file(requested)) {
        send_all(client, http_response(
            404, "Not Found",
            "<h1>404 Not Found</h1>",
            "text/html; charset=utf-8"));

        close_socket(client);
        return;
    }

    // Read HTML / CSS / JS / image
    auto body = read_file(requested);

    auto response = http_response(
        200,
        "OK",
        body,
        mime_type(requested));

    send_all(client, response);
    close_socket(client);
}

// ================= MAIN SERVER =================
int mainVserver(int argc, char** argv) {
    int port = 8020;

    if (argc > 1)
        port = std::stoi(argv[1]);

    if (port < 1 || port > 65535) {
        std::cerr << "Invalid port\n";
        return 1;
    }

#ifdef _WIN32
    WSADATA wsa{};

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    socket_t listener =
        ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (listener == INVALID_SOCKET_VALUE) {
        std::cerr << "socket() failed: "
            << last_socket_error() << '\n';

#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    int reuse = 1;

#ifdef _WIN32
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuse),
        sizeof(reuse));
#else
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
        &reuse, sizeof(reuse));
#endif

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port =
        htons(static_cast<unsigned short>(port));

    if (::bind(listener,
        reinterpret_cast<sockaddr*>(&address),
        sizeof(address)) < 0
        || ::listen(listener, SOMAXCONN) < 0) {

        std::cerr << "bind/listen failed: "
            << last_socket_error() << '\n';

        close_socket(listener);

#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    auto  max = [](int a, int b) {
        return a > b ? a : b;

        };
    // Create worker pool
    const auto workers = max(
        2u, std::thread::hardware_concurrency());

    ThreadPool pool(workers);

    std::cout
        << "HTTP server listening on "
        << "http://localhost:" << port << std::endl;
       // << "\nWorkers: " << workers << '\n';

    // Accept connections
    while (true) {
        sockaddr_in peer{};

#ifdef _WIN32
        int peerLen = sizeof(peer);
#else
        socklen_t peerLen = sizeof(peer);
#endif

        socket_t client = ::accept(
            listener,
            reinterpret_cast<sockaddr*>(&peer),
            &peerLen);

        if (client == INVALID_SOCKET_VALUE) {
            std::cerr << "accept failed: "
                << last_socket_error() << '\n';
            continue;
        }

        // Submit client to ThreadPool
        pool.submit([client] {
            handle_client(client);
            });
    }

    close_socket(listener);

#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}
