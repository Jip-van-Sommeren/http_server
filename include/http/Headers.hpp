#pragma once
#include <string>
#include <vector>
#include <variant>
#include <utility>

enum class TransferEncoding
{
    Chunked,
    Gzip,
    Deflate,
    Compress
};

struct ContentLength
{
    std::size_t length;
};

struct MediaType
{
    std::string type;
    std::string subtype;

    std::vector<std::pair<std::string, std::string>> parameters;
};

struct TransferEncodings
{
    std::vector<TransferEncoding> encodings;
};

struct HttpVersion
{
    int major = 1;
    int minor = 1;
};

using HeaderValue = std::variant<
    std::string,
    ContentLength,
    MediaType,
    TransferEncodings>;

struct Header
{
    std::string name;
    std::string value;

    std::size_t size() const noexcept;
};

using Headers = std::vector<Header>;