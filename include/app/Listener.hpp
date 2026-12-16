#pragma once
#include "app/Socket.hpp"
#include <cstdint>
#include <optional>
class Listener
{
public:
    explicit Listener(std::uint16_t port);

    std::optional<Socket> accept();

    int fd() const noexcept;
    void close();

private:
    Socket socket_;

    static Socket create_socket(std::uint16_t port);
};