#include "app/Buffer.hpp"
#include <stdexcept>
#include <assert.h>
#include <utility>

void Buffer::append(std::span<const char> data)
{
    storage_.insert(storage_.end(), data.begin(), data.end());
}

std::span<const char> Buffer::readable() const
{
    assert(readOffset_ <= storage_.size());
    return std::span<const char>(storage_.begin() + readOffset_, storage_.end());
}

void Buffer::consume(std::size_t count)
{

    if (count > size())
    {
        throw std::out_of_range("Buffer over-consumption");
    }

    readOffset_ += count;

    if (empty())
    {
        storage_.clear();
        readOffset_ = 0;
    }
    else if (readOffset_ >= 4096 &&
             readOffset_ >= storage_.size() / 2)
    {
        compact();
    }
}

void Buffer::compact()
{
    if (readOffset_ == 0)
        return;

    storage_.erase(
        storage_.begin(),
        storage_.begin() + readOffset_);

    readOffset_ = 0;
}

std::size_t Buffer::size() const
{
    return storage_.size() - readOffset_;
}
bool Buffer::empty() const
{
    return size() == 0;
}

Buffer::Buffer(Buffer &&other) noexcept
    : storage_(std::move(other.storage_)),
      readOffset_(std::exchange(other.readOffset_, 0))
{
}