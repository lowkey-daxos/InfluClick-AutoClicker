#include "app.h"

#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include <string>

// log next to the exe, makes debugging on someone else's pc a lot easier
void Log(const char* fmt, ...)
{
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) *(slash + 1) = 0;
    wcscat_s(path, L"influclick_log.txt");
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"a") != 0 || !f) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

std::string VkName(int vk)
{
    switch (vk) {
    case VK_F1:  return "F1";  case VK_F2:  return "F2";  case VK_F3:  return "F3";
    case VK_F4:  return "F4";  case VK_F5:  return "F5";  case VK_F6:  return "F6";
    case VK_F7:  return "F7";  case VK_F8:  return "F8";  case VK_F9:  return "F9";
    case VK_F10: return "F10"; case VK_F11: return "F11"; case VK_F12: return "F12";
    case VK_INSERT:   return "Ins";   case VK_DELETE: return "Del";
    case VK_HOME:     return "Home";  case VK_END:    return "End";
    case VK_PRIOR:    return "PgUp";  case VK_NEXT:   return "PgDn";
    case VK_PAUSE:    return "Pause";
    case VK_NUMPAD0:  return "Num0";  case VK_NUMPAD1: return "Num1";
    case VK_MULTIPLY: return "Num*";  case VK_ADD:     return "Num+";
    case VK_SUBTRACT: return "Num-";  case VK_DIVIDE:  return "Num/";
    default: {
        UINT scan = MapVirtualKey((UINT)vk, MAPVK_VK_TO_VSC);
        wchar_t wbuf[16] = {};
        if (GetKeyNameTextW((LONG)(scan << 16), wbuf, 16) > 0)
        {
            char cbuf[16] = {};
            WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, cbuf, 16, nullptr, nullptr);
            return cbuf;
        }
        char tmp[8]; std::snprintf(tmp, sizeof(tmp), "0x%02X", vk);
        return tmp;
    }
    }
}
