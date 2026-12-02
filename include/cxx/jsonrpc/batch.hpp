#pragma once

#include "cxx/jsonrpc/exception.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <variant>

namespace jsonrpc
{

using positional_parameter = std::vector<nlohmann::json>;
using named_parameter      = std::map<std::string, nlohmann::json>;

class BatchRequest
{
public:
  CXX_JSONRPC_API BatchRequest() noexcept = default;

  CXX_JSONRPC_API BatchRequest& AddMethodCall( const id_t& id, const std::string& name, const positional_parameter& params = {} )
  {
    nlohmann::json request = { { "method", name }, { "params", params }, { "jsonrpc", "2.0" } };
    if( std::get_if<std::int64_t>( &id ) != nullptr ) request["id"] = std::get<std::int64_t>( id );
    else
      request["id"] = std::get<std::string>( id );
    call.push_back( request );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNamedMethodCall( const id_t& id, const std::string& name, const named_parameter& params = {} )
  {
    nlohmann::json request = { { "method", name }, { "params", params }, { "jsonrpc", "2.0" } };
    if( std::get_if<std::int64_t>( &id ) != nullptr ) request["id"] = std::get<std::int64_t>( id );
    else
      request["id"] = std::get<std::string>( id );
    call.push_back( request );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNotificationCall( const std::string& name, const positional_parameter& params = {} )
  {
    call.push_back( { { "method", name }, { "params", params }, { "jsonrpc", "2.0" } } );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNamedNotificationCall( const std::string& name, const named_parameter& params = {} )
  {
    call.push_back( { { "method", name }, { "params", params }, { "jsonrpc", "2.0" } } );
    return *this;
  }

  CXX_JSONRPC_API const nlohmann::json& Build() const { return call; }

private:
  nlohmann::json call = nlohmann::json::array();
};

}  // namespace jsonrpc
