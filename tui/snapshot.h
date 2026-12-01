#pragma once

#include "model.h"

#include <string>

namespace taskmgr::tui {
    std::string snapshot(const Model& model, int width, int height);
}