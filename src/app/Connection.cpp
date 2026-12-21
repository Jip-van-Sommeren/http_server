#include "app/Connection.hpp"
#include <sys/socket.h>
#include <sys/errno.h>

Connection::Connection(Socket socket, Router &router)
    : socket_(std::move(socket)),
      session_(*this, router)
{
}

void Connection::on_readable()
{
    if (closeAfterWrite_)
        return;

    char buffer[8192];

    auto received = ::recv(
        socket_.fd(),
        buffer,
        sizeof(buffer),
        0);

    if (received == 0)
    {
        close_after_write();
        return;
    }

    if (received < 0)
    {
        if (errno == EAGAIN ||
            errno == EWOULDBLOCK ||
            errno == EINTR)
        {
            return;
        }

        closed_ = true;
        return;
    }

    readBuffer_.append(
        std::span<const char>{
            buffer,
            static_cast<std::size_t>(received)});

    session_.onData(readBuffer_);
}

void Connection::on_writable()
{
    while (!writeBuffer_.empty())
    {
        auto data = writeBuffer_.readable();

        auto sent = ::send(
            socket_.fd(),
            data.data(),
            data.size(),
            MSG_NOSIGNAL);

        if (sent < 0)
        {
            if (errno == EINTR)
                continue;

            if (errno == EAGAIN ||
                errno == EWOULDBLOCK)
            {
                return;
            }

            closed_ = true;
            return;
        }

        if (sent == 0)
            return;

        writeBuffer_.consume(
            static_cast<std::size_t>(sent));
    }

    if (closeAfterWrite_)
        closed_ = true;
}

void Connection::queue_write(std::string_view data)
{
    writeBuffer_.append(
        std::span<const char>{
            data.data(),
            data.size()});
}
void Connection::close()
{
    socket_.close();

    closed_ = true;
}
bool Connection::closed() const noexcept { return closed_; }

void Connection::close_after_write()
{
    closeAfterWrite_ = true;

    if (writeBuffer_.empty())
        closed_ = true;
}

bool Connection::wants_write() const noexcept
{
    return !writeBuffer_.empty();
}