#pragma once

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"
#include "REL/Relocation.h"

#include <unordered_set>
#include <shared_mutex>

using Lock = std::shared_mutex;
using ReadLocker = std::shared_lock<Lock>;
using WriteLocker = std::unique_lock<Lock>;

#define RELOCATION_OFFSET(SE, AE) REL::VariantOffset(SE, AE, 0).offset()
#define DEBUG_MODE

using namespace std::literals;
