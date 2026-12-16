#include "http/Request.hpp"
#include <unordered_map>

const std::unordered_map<std::string_view, Method> methodTypes{{"GET", Method::Get},
                                                               {"POST", Method::Post},
                                                               {"PUT", Method::Put},
                                                               {"DELETE", Method::Delete},
                                                               {"PATCH", Method::Patch},
                                                               {"HEAD", Method::Head},
                                                               {"OPTIONS", Method::Options},
                                                               {"CONNECT", Method::Connect},
                                                               {"TRACE", Method::Trace}};

Method get_method_from_string(const std::string_view methodStr)
{
    if (methodTypes.contains(methodStr))
    {
        return methodTypes.at(methodStr);
    }
    return Method::Unknown;
}

const std::unordered_map<Method, std::string> methodStrings{{Method::Get, "GET"},
                                                            {Method::Post, "POST"},
                                                            {Method::Put, "PUT"},
                                                            {Method::Delete, "DELETE"},
                                                            {Method::Patch, "PATCH"},
                                                            {Method::Head, "HEAD"},
                                                            {Method::Options, "OPTIONS"},
                                                            {Method::Connect, "CONNECT"},
                                                            {Method::Trace, "TRACE"}};

std::string method_to_string(Method method)
{
    if (methodStrings.contains(method))
    {
        return methodStrings.at(method);
    }
    return "UNKNOWN";
}