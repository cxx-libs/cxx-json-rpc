#pragma once

#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/json.hpp"
#include "cxx/jsonrpc/typemapper.hpp"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace jsonrpc
{

class Dispatcher
{
public:
  CXX_JSONRPC_API explicit Dispatcher()  = default;
  CXX_JSONRPC_API ~Dispatcher() noexcept = default;

  CXX_JSONRPC_API bool Add( const std::string& name, Method callback, const std::optional<std::vector<std::string>>& mapping )
  {
    if( contains( name ) ) return false;
    if( mapping ) callback.setParameterNames( mapping.value() );
    methods.try_emplace( name, std::make_unique<Method>( std::move( callback ) ) );
    return true;
  }

  CXX_JSONRPC_API bool Add( const std::string& name, Notification callback, const std::optional<std::vector<std::string>>& mapping )
  {
    if( contains( name ) ) return false;
    if( mapping ) callback.setParameterNames( mapping.value() );
    notifications.try_emplace( name, std::make_unique<Notification>( std::move( callback ) ) );
    return true;
  }

  CXX_JSONRPC_API nlohmann::json InvokeMethod( const std::string& name, const nlohmann::json& params ) const
  {
    auto method = methods.find( name );
    if( method == methods.end() ) throw exception( method_not_found, "method not found: " + name );
    jsonrpc::json_arguments args( params );                                // wraps the raw params
    auto                    r = method->second.get()->operator()( args );  // method returns jsonrpc::result
    return jsonrpc::to_json( r );

    //return method->second.get()->operator()( params );
  }

  CXX_JSONRPC_API void InvokeNotification( const std::string& name, const nlohmann::json& params ) const
  {
    auto notification = notifications.find( name );
    if( notification == notifications.end() ) throw exception( method_not_found, "notification not found: " + name );
    jsonrpc::json_arguments args( params );  // wraps the raw params
    notification->second.get()->operator()( args );

    //return notification->second.get()->operator()( params );
  }

  CXX_JSONRPC_API inline bool contains( const std::string& name ) const noexcept { return ( methods.find( name ) != methods.end() || notifications.find( name ) != notifications.end() ); }

  CXX_JSONRPC_API nlohmann::json listMethods() const
  {
    nlohmann::json json = nlohmann::json::array();
    for( const auto& [name, ptr]: methods )
    {
      nlohmann::json j;
      j["name"]        = name;
      j["description"] = ptr->getDescription();
      j["params"]      = nlohmann::json::array();
      for( const auto& param: ptr->getParameters() )
      {
        nlohmann::json p;
        p["cpp_type"]  = param.getType();
        p["json_type"] = param.getJSONType();
        p["name"]      = param.getName();
        j["params"].push_back( p );
      }
      json.push_back( j );
    }
    return json;
  }

  CXX_JSONRPC_API nlohmann::json listNotifications() const
  {
    nlohmann::json json = nlohmann::json::array();
    for( const auto& [name, ptr]: notifications )
    {
      nlohmann::json j;
      j["name"]        = name;
      j["description"] = ptr->getDescription();
      j["params"]      = nlohmann::json::array();
      for( const auto& param: ptr->getParameters() )
      {
        nlohmann::json p;
        p["cpp_type"]  = param.getType();
        p["json_type"] = param.getJSONType();
        p["name"]      = param.getName();
        j["params"].push_back( p );
      }
      json.push_back( j );
    }
    return json;
  }

  CXX_JSONRPC_API nlohmann::json listProcedures() const { return { { "notification", listNotifications() }, { "methods", listMethods() } }; }

private:
  std::unordered_map<std::string, std::unique_ptr<Method>>       methods;
  std::unordered_map<std::string, std::unique_ptr<Notification>> notifications;
};

}  // namespace jsonrpc
