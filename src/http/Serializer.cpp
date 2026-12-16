#include "http/Serializer.hpp"
#include <stdexcept>
#include <format>

std::string HttpSerializer::serialize(
    const Response &response)
{
    std::string output;

    output += std::format(
        "HTTP/{}.{} {} {}\r\n",
        response.version.major,
        response.version.minor,
        static_cast<int>(response.status),
        reasonPhrase(response.status));

    for (const auto &header : response.headers)
    {
        output += std::format(
            "{}: {}\r\n",
            header.name,
            header.value);
    }

    if (response.metaData.contentLength)
    {
        output += std::format(
            "Content-Length: {}\r\n",
            *response.metaData.contentLength);
    }

    if (!response.metaData.keepAlive)
        output += "Connection: close\r\n";

    output += "\r\n";

    if (response.metaData.sendBody)
        output += response.body;

    return output;
}