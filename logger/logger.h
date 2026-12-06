#pragma once
#include <string>
#include <vector>

class Logger
{
public:
    static std::vector<std::string> Logs;
    static void log(std::string log);
};