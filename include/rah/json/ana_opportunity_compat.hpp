// Drop-in replacement for rAh_1's "ana/opportunity/json.hpp": same names in ana::opportunity.
#pragma once
#include "rah/json/json.hpp"
namespace ana::opportunity {
using rah::json::Json;
using rah::json::sha256;
using rah::json::digest;
using rah::json::read_file;
using rah::json::write_file;
using rah::json::write_file_atomic;
using rah::json::positive;
}  // namespace ana::opportunity
