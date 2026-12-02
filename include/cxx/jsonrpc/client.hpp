#pragma once

#include "cxx/jsonrpc/batch.hpp"
#include "cxx/jsonrpc/error.hpp"
#include "cxx/jsonrpc/exception.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/iclientconnector.hpp"

#include <cstdint>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
namespace jsonrpc
{

class Response
{
public:
  enum class type : std::uint8_t
  {
    single,
    batch
  };
  Response() = delete;
  //Response(const id_t& id, const nlohmann::json& json) : id(id), result(json) {}
  Response( const std::string_view answer, const type t )
  {
    try
    {
      result = nlohmann::json::parse( answer );
    }
    catch( const nlohmann::json::parse_error& e )
    {
      exception( parse_error, std::string( "invalid JSON response from server: " ) + e.what() );
    }
    if( t == type::batch )
    {
      if( !result.is_array() ) throw exception( parse_error, "invalid JSON response from server: expected array" );
      for( const auto& a: result ) parse_answer_batch( a );
    }
    else
      parse_answer( result );
  }
  template<typename T> T get( const id_t& id )
  {
    if( m_results.find( id ) != m_results.end() )
    {
      try
      {
        return m_results[id].get<T>();
      }
      catch( const nlohmann::json::type_error& e )
      {
        throw exception( parse_error, "invalid return type: " + std::string( e.what() ) );
      }
    }

    // Search in errors map
    if( m_errors.find( id ) != m_errors.end() ) { throw exception( m_errors[id].code(), m_errors[id].message(), m_errors[id].data().is_null() ? "" : m_errors[id].data().dump() ); }

    throw exception( parse_error, "no result found for id "
                                    + std::visit(
                                      []( const auto& v )
                                      {
                                        if constexpr( std::is_same_v<std::decay_t<decltype( v )>, std::string> ) return v;
                                        else
                                          return std::to_string( v );
                                      },
                                      id ) );
  }

  std::size_t null_id_error_count() const noexcept { return m_nullid_errors.size(); }

  std::size_t id_error_count() const noexcept { return m_errors.size(); }

  std::size_t request_count() const noexcept { return m_results.size(); }

  std::size_t total_count() const noexcept { return null_id_error_count() + id_error_count() + request_count(); }

  const std::vector<error>& null_id_errors() const noexcept { return m_nullid_errors; }

  bool has_id_errors() const noexcept { return !m_errors.empty(); }

  bool has_null_id_errors() const noexcept { return !m_nullid_errors.empty(); }

  bool has_errors() const noexcept { return has_id_errors() || has_null_id_errors(); }

private:
  void parse_answer( const nlohmann::json a )
  {
    if( !a.contains( "jsonrpc" ) || !a["jsonrpc"].is_string() || a["jsonrpc"] != "2.0" ) throw exception( internal_error, "The 'jsonrpc' key is either missing or its value is invalid (expected '2.0')." );
    if( !a.contains( "id" ) || !( a["id"].is_null() || a["id"].is_string() || a["id"].is_number_integer() ) ) throw exception( internal_error, "The 'id' key is either missing or its type is invalid (expected 'null', 'string', 'integer')." );
    if( a.contains( "error" ) && a.contains( "result" ) ) throw exception( internal_error, "'error' and 'result' keys cannot both be present." );
    if( a.contains( "error" ) && a["error"].is_object() ) throw exception( a["error"]["code"].get<std::int64_t>(), a["error"]["message"].get<std::string>(), a["error"].contains( "data" ) ? a["error"]["data"].dump() : "" );
    if( a.contains( "result" ) )
    {
      if( a["id"].is_string() ) m_results.try_emplace( a["id"].get<std::string>(), a["result"].get<nlohmann::json>() );
      else
        m_results.try_emplace( a["id"].get<std::int64_t>(), a["result"].get<nlohmann::json>() );
    }
    else
      throw exception( internal_error, "invalid server response: neither 'result' nor 'error' fields found" );
  }
  void parse_answer_batch( const nlohmann::json a )
  {
    if( !a.contains( "jsonrpc" ) || !a["jsonrpc"].is_string() || a["jsonrpc"] != "2.0" ) m_nullid_errors.emplace_back( internal_error, "The 'jsonrpc' key is either missing or its value is invalid (expected '2.0').", a );
    else if( !a.contains( "id" ) || !( a["id"].is_null() || a["id"].is_string() || a["id"].is_number_integer() ) )
      m_nullid_errors.emplace_back( internal_error, "The 'id' key is either missing or its type is invalid (expected 'null', 'string', 'integer').", a );
    else if( a.contains( "error" ) && a.contains( "result" ) )
      m_nullid_errors.emplace_back( internal_error, "'error' and 'result' keys cannot both be present.", a );
    else
    {
      std::optional<id_t> id;
      if( a["id"].is_string() ) id = a["id"].get<std::string>();
      else if( a["id"].is_number_integer() )
        id = a["id"].get<std::int64_t>();

      if( a.contains( "error" ) && a["error"].is_object() )
      {
        if( id.has_value() ) m_errors.try_emplace( id.value(), a["error"]["code"].get<std::int64_t>(), a["error"]["message"].get<std::string>(), a["error"].contains( "data" ) ? a["error"]["data"] : nullptr );
        else
          m_nullid_errors.emplace_back( a["error"]["code"].get<std::int64_t>(), a["error"]["message"].get<std::string>(), a["error"].contains( "data" ) ? a["error"]["data"] : nullptr );
      }
      else if( a.contains( "result" ) )
        m_results.try_emplace( id.value(), a["result"] );
      else
        m_nullid_errors.emplace_back( internal_error, "invalid server response: neither 'result' nor 'error' fields found" );
    }
  }

  std::unordered_map<id_t, nlohmann::json> m_results;
  std::unordered_map<id_t, error>          m_errors;
  std::vector<error>                       m_nullid_errors;

public:
  //id_t           id;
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

  template<typename T = nlohmann::json> T CallMethod( const id_t& id, const std::string_view name ) { return call_method( id, name ).get<T>( id ); }
  template<typename T = nlohmann::json> T CallMethod( const id_t& id, const std::string_view name, const positional_parameter& params ) { return call_method( id, name, params ).get<T>( id ); }

  template<typename T = nlohmann::json> T CallMethodNamed( const id_t& id, const std::string_view name ) { return call_method( id, name ).get<T>( id ); }
  template<typename T = nlohmann::json> T CallMethodNamed( const id_t& id, const std::string_view name, const named_parameter& params ) { return call_method( id, name, params ).get<T>( id ); }

  CXX_JSONRPC_API void CallNotification( const std::string_view name ) { call_notification( name ); }
  CXX_JSONRPC_API void CallNotification( const std::string_view name, const positional_parameter& params ) { call_notification( name, params ); }

  CXX_JSONRPC_API void CallNotificationNamed( const std::string_view name ) { call_notification( name ); }
  CXX_JSONRPC_API void CallNotificationNamed( const std::string_view name, const named_parameter& params ) { call_notification( name, params ); }

  CXX_JSONRPC_API Response BatchCall( const BatchRequest& request ) { return Response( connector.SendRequest( request.Build().dump() ), Response::type::batch ); }

protected:
  IClientConnector& connector;

private:
  Response call_method( const id_t& id, const std::string_view name, const nlohmann::json& params = nullptr ) const { return Response( connector.SendRequest( to_request( id, name, params ) ), Response::type::single ); }

  void call_notification( const std::string_view name, const nlohmann::json& params = nullptr ) { connector.SendRequest( to_request( std::nullopt, name, params ) ); }
};

}  // namespace jsonrpc
