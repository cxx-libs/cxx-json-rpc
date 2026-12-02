#pragma once

#include "cxx/jsonrpc/batch.hpp"
#include "cxx/jsonrpc/exception.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/iclientconnector.hpp"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

namespace jsonrpc
{

struct Response
{
  id_t           id;
  nlohmann::json result;
};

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

class JsonRpcClient
{
public:
  CXX_JSONRPC_API explicit JsonRpcClient( IClientConnector& connector ) noexcept : connector( connector ) {}
  CXX_JSONRPC_API explicit JsonRpcClient() = delete;
  CXX_JSONRPC_API virtual ~JsonRpcClient() = default;

  template<typename T = nlohmann::json> T CallMethod( const id_t& id, const std::string_view name ) { return call_method( id, name ).result.get<T>(); }
  template<typename T = nlohmann::json> T CallMethod( const id_t& id, const std::string_view name, const positional_parameter& params ) { return call_method( id, name, params ).result.get<T>(); }

  template<typename T = nlohmann::json> T CallMethodNamed( const id_t& id, const std::string_view name ) { return call_method( id, name ).result.get<T>(); }
  template<typename T = nlohmann::json> T CallMethodNamed( const id_t& id, const std::string_view name, const named_parameter& params ) { return call_method( id, name, params ).result.get<T>(); }

  CXX_JSONRPC_API void CallNotification( const std::string_view name ) { call_notification( name ); }
  CXX_JSONRPC_API void CallNotification( const std::string_view name, const positional_parameter& params ) { call_notification( name, params ); }

  CXX_JSONRPC_API void CallNotificationNamed( const std::string_view name ) { call_notification( name ); }
  CXX_JSONRPC_API void CallNotificationNamed( const std::string_view name, const named_parameter& params ) { call_notification( name, params ); }

  CXX_JSONRPC_API BatchResponse BatchCall( const BatchRequest& request )
  {
    try
    {
      nlohmann::json response = nlohmann::json::parse( connector.SendRequest( request.Build().dump() ) );
      if( !response.is_array() ) throw exception( parse_error, "invalid JSON response from server: expected array" );
      return BatchResponse( std::move( response ) );
    }
    catch( const nlohmann::json::parse_error& e )
    {
      throw exception( parse_error, std::string( "invalid JSON response from server: " ) + e.what() );
    }
  }

protected:
  IClientConnector& connector;

private:
  Response call_method( const id_t& id, const std::string_view name, const nlohmann::json& params = nullptr ) const
  {
    try
    {
      nlohmann::json response = nlohmann::json::parse( connector.SendRequest( to_request( id, name, params ) ) );
      if( !response.contains( "jsonrpc" ) || !response["jsonrpc"].is_string() || response["jsonrpc"] != "2.0" ) throw exception( internal_error, "The 'jsonrpc' key is either missing or its value is invalid (expected '2.0')." );
      if( !response.contains( "id" ) || !( response["id"].is_null() || response["id"].is_string() || response["id"].is_number_integer() ) )
        throw exception( internal_error, "The 'id' key is either missing or its type is invalid (expected 'null', 'string', 'integer')." );
      if( response.contains( "error" ) && response.contains( "result" ) ) throw exception( internal_error, "'error' and 'result' keys cannot both be present." );

      if( response.contains( "error" ) && response["error"].is_object() ) throw fromJson( response["error"] );
      else if( response.contains( "error" ) && response["error"].is_string() )
        throw exception( internal_error, response["error"] );

      if( response.contains( "result" ) )
      {
        if( response["id"].is_string() ) return Response{ response["id"].get<std::string>(), response["result"].get<nlohmann::json>() };
        else
          return Response{ response["id"].get<int>(), response["result"].get<nlohmann::json>() };
      }
      throw exception( internal_error, "invalid server response: neither 'result' nor 'error' fields found" );
    }
    catch( const nlohmann::json::parse_error& e )
    {
      throw exception( parse_error, std::string( "invalid JSON response from server: " ) + e.what() );
    }
  }

  void call_notification( const std::string_view name, const nlohmann::json& params = nullptr ) { connector.SendRequest( to_request( std::nullopt, name, params ) ); }
};

}  // namespace jsonrpc
