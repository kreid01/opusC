#include "logger.h"

std::vector<std::string> Logger::Logs;

void Logger::log(std::string log)
{
    Logs.push_back(log);
}