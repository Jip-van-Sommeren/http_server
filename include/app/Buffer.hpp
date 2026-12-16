#pragma once

#include <span>
#include <vector>

class Buffer
{
public:
    Buffer(Buffer &&other) noexcept;
    Buffer() = default;
    void append(std::span<const char> data);
    std::span<const char> readable() const;
    void consume(std::size_t count);

    std::size_t size() const;
    bool empty() const;

private:
    void compact();
    std::vector<char> storage_;
    std::size_t readOffset_ = 0;
};