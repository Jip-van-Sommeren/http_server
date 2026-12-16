#pragma once
#include <functional>
#include "../http/Request.hpp"
#include "../http/Response.hpp"
using Handler =
    std::function<Response(const Request &)>;