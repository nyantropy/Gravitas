#pragma once

#include <string>

class ITextClipboard
{
    public:
    virtual ~ITextClipboard();
    virtual std::string readText() const                   = 0;
    virtual bool        writeText(const std::string& text) = 0;
};
