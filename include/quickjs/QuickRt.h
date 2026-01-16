#pragma once

#include "quickjs.h"
#include <optional>

class QuickRt
{
    static JSContext *ctx;
    static JSRuntime *rt;

    static JSValue config_class;

  public:
    static void InitRuntime();

    static std::optional<JSValue> GetFunction(const char *name);

    static JSValue ConfigClass();

    static void SetConfigClass(JSValue cls);

    static JSContext *JSContext();

    static void DestroyInstance();
};
