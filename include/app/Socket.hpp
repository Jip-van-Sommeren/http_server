#pragma once

class Socket
{
public:
    explicit Socket(int fd) noexcept;
    ~Socket();

    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;

    Socket(Socket &&other) noexcept;
    Socket &operator=(Socket &&other) noexcept;

    int fd() const noexcept;
    bool valid() const noexcept;

    void close() noexcept;
    void set_non_blocking(bool enabled);
    bool is_non_blocking() const;

private:
    int fd_ = -1;
};