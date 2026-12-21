#pragma once

#include <windows.h>

#include <atlbase.h>

// 型別庫已定義的型別會被 #import 自動排除並發出 C4192，屬預期行為
#pragma warning(push)
#pragma warning(disable : 4192)
#import <mstscax.dll> raw_interfaces_only, raw_native_types, no_namespace, named_guids
#pragma warning(pop)
