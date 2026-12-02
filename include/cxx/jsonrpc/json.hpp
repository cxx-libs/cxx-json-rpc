#pragma once
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"

#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace jsonrpc
{

using positional_parameter = std::vector<nlohmann::json>;
using named_parameter      = std::unordered_map<std::string, nlohmann::json>;

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const nlohmann::json& params = nullptr )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.is_null() && ( params.is_array() || params.is_object() ) ) j["params"] = params;
  return j.dump();
}

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const positional_parameter& params )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.empty() ) j["params"] = params;
  return j.dump();
}

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const named_parameter& params )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.empty() ) j["params"] = params;
  return j.dump();
}

}  // namespace jsonrpc
