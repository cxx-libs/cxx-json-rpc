#pragma once

#include "cxx/jsonrpc/dispatcher.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"
#include "cxx/jsonrpc/json.hpp"

#include <initializer_list>
#include <iostream>
#include <string>

namespace jsonrpc
{

class request
{
public:
  CXX_JSONRPC_API                request( const std::optional<id_t>& id, const std::string_view name, const std::optional<nlohmann::json>& params = std::nullopt ) : m_id( id ), m_name( name ), m_params( params ) {}
  CXX_JSONRPC_API                request( const std::string_view name, const std::optional<nlohmann::json>& params = std::nullopt ) : m_name( name ), m_params( params ), m_notification( true ) {}
  CXX_JSONRPC_API static request error( const std::string_view error )
  {
    request r;
    r.set_error( error );
    return r;
  }
  CXX_JSONRPC_API std::string_view name() const noexcept { return m_name; }
  CXX_JSONRPC_API const std::optional<id_t>& id() const noexcept { return m_id; }
  CXX_JSONRPC_API const std::optional<nlohmann::json>& params() const noexcept { return m_params; }
  CXX_JSONRPC_API bool                                 is_notification() const noexcept { return m_notification; }
  bool                                                 has_error() const noexcept { return !m_error.empty(); }
  const std::string&                                   get_error() const noexcept { return m_error; }

private:
  CXX_JSONRPC_API               request() = default;
  void                          set_error( const std::string_view error ) { m_error = error; }
  std::string                   m_error;
  std::optional<id_t>           m_id;
  std::string                   m_name;
  std::optional<nlohmann::json> m_params;
  bool                          m_notification{ false };
};

class requests
{
public:
  requests() = default;
  requests( const std::string_view ret )
  {
    if( ret.empty() ) return;
    nlohmann::json json;
    try
    {
      json = nlohmann::json::parse( ret );
    }
    catch( const nlohmann::json::parse_error& e )
    {
      m_error = to_error( std::nullopt, parse_error, std::string( "parse error: " ) + e.what() );
      return;
    }
    if( json.is_array() )
    {
      batch = true;
      if( json.empty() )
      {
        m_error = to_error( std::nullopt, invalid_request, "invalid request: empty batch" );
        return;
      }
      for( nlohmann::json& r: json ) { HandleSingleRequest( r ); }
    }
    else if( json.is_object() ) { HandleSingleRequest( json ); }
    else
    {
      m_error = to_error( std::nullopt, invalid_request, "invalid request: expected array or object" );
      return;
    }
  }
  std::size_t                 size() const noexcept { return m_requests.size(); }
  bool                        is_batch() const noexcept { return batch; }
  const request&              operator[]( std::size_t i ) const noexcept { return m_requests[i]; }
  bool                        has_error() const noexcept { return !m_error.empty(); }
  const std::string&          get_error() const noexcept { return m_error; }
  const std::vector<request>& get_requests() const noexcept { return m_requests; }

private:
  void HandleSingleRequest( const nlohmann::json& r )
  {
    std::optional<id_t> id2;
    try
    {
      if( r.contains( "id" ) )
      {
        if( r["id"].is_string() ) id2 = r["id"].get<std::string>();
        else if( r["id"].is_number_integer() || r["id"].is_number_unsigned() )
          id2 = r["id"].get<std::int64_t>();
      }
      if( !r.contains( "jsonrpc" ) || !r["jsonrpc"].is_string() || r["jsonrpc"] != "2.0" ) throw exception( invalid_request, R"(invalid request: missing jsonrpc field set to "2.0")" );
      if( r.contains( "id" ) && !( r.contains( "id" ) && ( r["id"].is_number_integer() || r["id"].is_string() || r["id"].is_null() ) ) ) throw exception( invalid_request, "invalid request: id field must be a number, string or null" );

      if( !r.contains( "method" ) || !r["method"].is_string() ) throw exception( invalid_request, "invalid request: method field must be a string" );
      if( r.contains( "params" ) && !( r["params"].is_array() || r["params"].is_object() || r["params"].is_null() ) ) throw exception( invalid_request, "invalid request: params field must be an array, object or null" );
      std::optional<nlohmann::json> parameters;
      if( r.contains( "params" ) && !r["params"].is_null() ) parameters = r["params"];
      else
        parameters = nlohmann::json::array();
      std::string method = r["method"].get<std::string>();
      if( r.contains( "id" ) ) m_requests.emplace_back( id2, method, parameters );
      else
        m_requests.emplace_back( method, parameters );
    }
    catch( const exception& e )
    {
      m_requests.emplace_back( request::error( to_error( id2, e.code(), e.message() ) ) );
    }
    catch( const std::exception& e )
    {
      m_requests.emplace_back( request::error( to_error( id2, internal_error, std::string( "internal server error: " ) + e.what() ) ) );
    }
    catch( ... )
    {
      m_requests.emplace_back( request::error( to_error( id2, internal_error, "internal server error" ) ) );
    }
  }
  std::string          m_error;
  std::vector<request> m_requests;
  bool                 batch{ false };
};

class JsonRpcServer
{
public:
  CXX_JSONRPC_API explicit JsonRpcServer()  = default;
  CXX_JSONRPC_API ~JsonRpcServer() noexcept = default;

  CXX_JSONRPC_API bool Add( const std::string& name, Method callback, const std::initializer_list<std::string>& mapping = {} )
  {
    if( name.rfind( "rpc.", 0 ) == 0 ) return false;
    if( mapping.size() == 0 ) return m_dispatcher.Add( name, std::move( callback ), std::nullopt );
    else
      return m_dispatcher.Add( name, std::move( callback ), mapping );
  }

  CXX_JSONRPC_API bool Add( const std::string& name, Notification callback, const std::initializer_list<std::string>& mapping = {} )
  {
    if( name.rfind( "rpc.", 0 ) == 0 ) return false;
    if( mapping.size() == 0 ) return m_dispatcher.Add( name, std::move( callback ), std::nullopt );
    else
      return m_dispatcher.Add( name, std::move( callback ), mapping );
  }

  CXX_JSONRPC_API nlohmann::json getMethodList() const { return m_dispatcher.listMethods(); }

  CXX_JSONRPC_API nlohmann::json getNotificationList() const { return m_dispatcher.listNotifications(); }

  CXX_JSONRPC_API nlohmann::json getProcedures() { return m_dispatcher.listProcedures(); }

  CXX_JSONRPC_API std::optional<std::string> HandleRequest( const std::string_view requestString )
  {
    requests re( requestString );
    if( re.has_error() ) return re.get_error();
    if( re.size() == 0 ) return std::nullopt;
    if( re.is_batch() ) return HandleBatchRequest( re );
    else
      return HandleSingleRequest( re[0] );
  }

private:
  Dispatcher m_dispatcher;

  std::optional<std::string> HandleSingleRequest( const request& re )
  {
    if( re.has_error() ) return re.get_error();
    try
    {
      return ProcessSingleRequest( re );
    }
    catch( const exception& e )
    {
      return to_error( re.id(), e.code(), e.message(), !e.data().empty() ? nlohmann::json::parse( e.data() ) : nullptr );
    }
    catch( const std::exception& e )
    {
      return to_error( re.id(), internal_error, std::string( "internal server error: " ) + e.what() );
    }
    catch( ... )
    {
      return to_error( re.id(), internal_error, "internal server error" );
    }
  }

  std::optional<std::string> HandleBatchRequest( const requests& re )
  {
    std::string ret;
    bool        first = true;
    for( std::size_t i = 0; i != re.size(); ++i )
    {
      auto one = HandleSingleRequest( re[i] );
      if( !one ) continue;
      ret += first ? "[" : ",";
      first = false;
      ret += *one;
    }
    if( first ) return std::nullopt;
    return ret + "]";
  }

  std::optional<std::string> ProcessSingleRequest( const request& re ) const
  {
    if( re.is_notification() )
    {
      try
      {
        m_dispatcher.InvokeNotification( re.name().data(), re.params() );
      }
      catch( ... )
      {
      }
      return std::nullopt;
    }
    else
      return to_response( re.id().value(), m_dispatcher.InvokeMethod( re.name().data(), re.params() ) );
  }
};

}  // namespace jsonrpc
