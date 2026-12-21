#include "net/Router.hpp"
#include <stdexcept>

void Router::add(
    Method method,
    std::string path,
    Handler handler)
{
    routes_[std::move(path)].insert_or_assign(
        method,
        std::move(handler));
}

std::string Router::allowedMethods(
    const MethodHandlers &handlers) const
{
    std::string result;

    for (const auto &[method, handler] : handlers)
    {
        if (!result.empty())
            result += ", ";

        result += method_to_string(method);
    }

    if (handlers.contains(Method::Get) &&
        !handlers.contains(Method::Head))
    {
        result += ", HEAD";
    }

    return result;
}

Response Router::dispatch(const Request &request) const
{
    auto route = routes_.find(request.requestLine.path);

    if (route == routes_.end())
    {
        return Response{
            .version = {1, 1},
            .status = StatusCode::NotFound,
            .headers = {{"Content-Type", "text/plain"}},
            .metaData = {},
            .body = "Not Found"};
    }

    const auto &handlers = route->second;

    auto handler = handlers.find(request.requestLine.method);

    if (handler == handlers.end() &&
        request.requestLine.method == Method::Head)
    {
        handler = handlers.find(Method::Get);
    }

    if (handler == handlers.end())
    {
        return Response{
            .version = {1, 1},
            .status = StatusCode::MethodNotAllowed,
            .headers = {
                {"Content-Type", "text/plain"},
                {"Allow", allowedMethods(handlers)}},
            .metaData = {},
            .body = "Method Not Allowed"};
    }

    return handler->second(request);
}