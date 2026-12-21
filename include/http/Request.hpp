#pragma once
#include <string>
#include <optional>
#include <string_view>
#include <vector>
#include "Headers.hpp"

enum class Method
{
    Get,
    Post,
    Put,
    Delete,
    Patch,
    Head,
    Options,
    Connect,
    Trace,
    Unknown
};

Method get_method_from_string(std::string_view methodStr);
std::string method_to_string(Method method);

struct RequestMetadata
{
    std::optional<std::size_t> contentLength;
    std::vector<TransferEncoding> transferEncodings;
    bool keepAlive = true;
};

struct RequestLine
{
    Method method;
    std::string methodToken;
    std::string target;
    std::string path;
    std::optional<std::string> query;
    HttpVersion version;
};

struct Request
{
    RequestLine requestLine;
    Headers headers;
    RequestMetadata metaData;

    std::string body;
};