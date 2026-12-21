#pragma once

#include <string>
#include <optional>
#include "Headers.hpp"

enum class StatusCode
{
    Ok = 200,
    Created = 201,
    Accepted = 202,
    NonAuthoritativeInformation = 203,
    NoContent = 204,
    ResetContent = 205,
    PartialContent = 206,
    MultipleChoices = 300,
    MovedPermanently = 301,
    Found = 302,
    PermanentRedirect = 308,
    BadRequest = 400,
    Unauthorized = 401,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    NotAcceptable = 406,
    ProxyAuthenticationRequired = 407,
    RequestTimeOut = 408,
    Conflict = 409,
    ContentTooLarge = 413,
    RequestHeaderFieldsTooLarge = 431,
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateWay = 502,
    ServiceUnavailable = 503,
    GatewayTimeout = 504,
    HTTPVersionNotSupported = 505
};

struct ResponseMetadata
{
    bool keepAlive = true;
    bool sendBody = true;
    std::optional<std::size_t> contentLength;
};

struct Response
{
    HttpVersion version;
    StatusCode status = StatusCode::Ok;

    Headers headers;
    ResponseMetadata metaData;

    std::string body;
};

std::string_view reasonPhrase(StatusCode status);