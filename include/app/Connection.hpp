#pragma once
#include "Socket.hpp"
#include "Buffer.hpp"
#include "http/Session.hpp"
#include <string_view>

class Connection
{
public:
    Connection(Socket socket, Router &router);

    void on_readable();
    void on_writable();

    void queue_write(std::string_view data);
    void close_after_write();

    bool closed() const noexcept;
    bool wants_write() const noexcept;

    void close();

private:
    Socket socket_;

    Buffer readBuffer_;
    Buffer writeBuffer_;

    bool closed_ = false;
    bool closeAfterWrite_ = false;

    HttpSession session_;
};