#include "http/Headers.hpp"

std::size_t Header::size() const noexcept
{
    return name.size() + value.size();
}