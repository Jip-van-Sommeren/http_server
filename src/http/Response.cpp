#include "http/Response.hpp"
#include <unordered_map>

const std::unordered_map<StatusCode, std::string_view> statusMap = {
    // 2xx - Successful
    {StatusCode::Ok, "OK"},
    {StatusCode::Created, "Created"},
    {StatusCode::Accepted, "Accepted"},
    {StatusCode::NonAuthoritativeInformation, "Non-Authoritative Information"},
    {StatusCode::NoContent, "No Content"},
    {StatusCode::ResetContent, "Reset Content"},
    {StatusCode::PartialContent, "Partial Content"},

    // 3xx - Redirection
    {StatusCode::MultipleChoices, "Multiple Choices"},
    {StatusCode::MovedPermanently, "Moved Permanently"},
    {StatusCode::Found, "Found"},
    {StatusCode::PermanentRedirect, "Permanent Redirect"},

    // 4xx - Client Error
    {StatusCode::BadRequest, "Bad Request"},
    {StatusCode::Unauthorized, "Unauthorized"},
    {StatusCode::Forbidden, "Forbidden"},
    {StatusCode::NotFound, "Not Found"},
    {StatusCode::MethodNotAllowed, "Method Not Allowed"},
    {StatusCode::NotAcceptable, "Not Acceptable"},
    {StatusCode::ProxyAuthenticationRequired, "Proxy Authentication Required"},
    {StatusCode::RequestTimeOut, "Request Timeout"},
    {StatusCode::Conflict, "Conflict"},
    {StatusCode::ContentTooLarge, "Content Too Large"},
    {StatusCode::RequestHeaderFieldsTooLarge, "Request Header Fields Too Large"},

    // 5xx - Server Error
    {StatusCode::InternalServerError, "Internal Server Error"},
    {StatusCode::NotImplemented, "Not Implemented"},
    {StatusCode::BadGateWay, "Bad Gateway"},
    {StatusCode::ServiceUnavailable, "Service Unavailable"},
    {StatusCode::GatewayTimeout, "Gateway Timeout"},
    {StatusCode::HTTPVersionNotSupported, "HTTP Version Not Supported"}};

std::string_view reasonPhrase(StatusCode status)
{
    auto it = statusMap.find(status);

    if (it == statusMap.end())
        return {};

    return it->second;
}