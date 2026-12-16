#pragma once
#include "http/Request.hpp"
#include "Handler.hpp"

class Router
{
public:
    void add(Method method,
             std::string path,
             Handler handler);

    Response dispatch(const Request &request) const;

private:
    using MethodHandlers = std::unordered_map<Method, Handler>;

    std::unordered_map<std::string, MethodHandlers> routes_;

    std::string allowedMethods(
        const MethodHandlers &handlers) const;
};