#pragma once
#include <string>

namespace Engine{

namespace StringUtility {
std::wstring ConvertString(const std::string &str);
std::string ConvertString(const std::wstring &wstr);
} // namespace StringUtility

} // namespace Engine
