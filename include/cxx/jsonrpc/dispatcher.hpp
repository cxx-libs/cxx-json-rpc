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

  CXX_JSONRPC_API bool Add( const std::string& name, Method callback, const std::vector<std::string>& mapping = {} )
  {
    if( contains( name ) ) return false;
    methods.try_emplace( name, std::make_unique<Method>( std::move( callback ), mapping ) );
    return true;
  }

  CXX_JSONRPC_API bool Add( const std::string& name, Notification callback, const std::vector<std::string>& mapping = {} )
  {
    if( contains( name ) ) return false;
    notifications.try_emplace( name, std::make_unique<Notification>( std::move( callback ), mapping ) );
    return true;
  }

  CXX_JSONRPC_API result InvokeMethod( const std::string& name, const json_arguments& params ) const
  {
    auto method = methods.find( name );
    if( method == methods.end() ) throw exception( method_not_found, "method not found: " + name );
    return method->second.get()->operator()( params );
  }

  CXX_JSONRPC_API void InvokeNotification( const std::string& name, const json_arguments& params ) const
  {
    auto notification = notifications.find( name );
    if( notification == notifications.end() ) throw exception( method_not_found, "notification not found: " + name );
    notification->second.get()->operator()( params );
  }

  CXX_JSONRPC_API inline bool contains( const std::string& name ) const noexcept { return ( methods.find( name ) != methods.end() || notifications.find( name ) != notifications.end() ); }

  CXX_JSONRPC_API std::string listMethods() const { return list( methods ); }

  CXX_JSONRPC_API std::string listNotifications() const { return list( notifications ); }

  CXX_JSONRPC_API std::string listProcedures() const { return R"({"notification":)" + listNotifications() + R"(,"methods":)" + listMethods() + '}'; }

private:
  const std::string to_string( const param_t& param ) const
  {
    std::string json;
    json += R"({"cpp_type":")" + std::string( param.getType() ) + R"(","json_type":")" + std::string( param.getJSONType() ) + R"(","name":")" + param.getName() + R"("})";
    return json;
  }
  template<typename T> std::string list( const std::unordered_map<std::string, std::unique_ptr<T>>& r ) const
  {
    std::string json( 1, '[' );
    bool        firstMethod = true;
    for( const auto& [name, ptr]: r )
    {
      if( !firstMethod ) json += ',';
      firstMethod = false;
      json += R"({"name":")" + name + R"(","description":")" + std::string( ptr->getDescription() ) + R"(","params":[)";
      bool firstParam = true;
      for( const auto& param: ptr->getParameters() )
      {
        if( !firstParam ) json += ',';
        firstParam = false;
        json += to_string( param );
      }
      json += "]}";
    }
    json += ']';
    return json;
  }
  std::unordered_map<std::string, std::unique_ptr<Method>>       methods;
  std::unordered_map<std::string, std::unique_ptr<Notification>> notifications;
};

}  // namespace jsonrpc
