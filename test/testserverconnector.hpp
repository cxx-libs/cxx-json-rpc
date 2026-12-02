#pragma once
#include "doctest/doctest.h"

#include <cxx/jsonrpc/server.hpp>
#include <iostream>

using namespace jsonrpc;

class TestServerConnector
{
public:
  explicit TestServerConnector( JsonRpcServer& handler ) : handler( handler ) {}

  void                  SendRawRequest( const std::string& request ) { raw_response = handler.HandleRequest( request ); }
  void                  SendRequest( const nlohmann::json& request ) { SendRawRequest( request.dump() ); }
  static nlohmann::json BuildMethodCall( const nlohmann::json& id, const std::string& name, const nlohmann::json& params ) { return { { "id", id }, { "method", name }, { "params", params }, { "jsonrpc", "2.0" } }; }
  void                  CallMethod( const nlohmann::json& id, const std::string& name, const nlohmann::json& params ) { SendRequest( BuildMethodCall( id, name, params ) ); }
  static nlohmann::json BuildNotificationCall( const std::string& name, const nlohmann::json& params ) { return { { "method", name }, { "params", params }, { "jsonrpc", "2.0" } }; }
  void                  CallNotification( const std::string& name, const nlohmann::json& params ) { SendRequest( BuildNotificationCall( name, params ) ); }

  nlohmann::json VerifyMethodResult( const nlohmann::json& id )
  {
    nlohmann::json result = nlohmann::json::parse( raw_response.value() );
    return VerifyMethodResult( id, result );
  }

  static nlohmann::json VerifyMethodResult( const nlohmann::json& id, nlohmann::json& result )
  {
    REQUIRE( !result.contains( "error" ) );
    REQUIRE( result["jsonrpc"] == "2.0" );
    REQUIRE( result["id"] == id );
    REQUIRE( result.contains( "result" ) );
    return result["result"];
  }

  nlohmann::json VerifyBatchResponse()
  {
    if( !raw_response.has_value() ) return nullptr;
    // Notification-only batch => no response
    if( raw_response.value().empty() ) return nullptr;

    nlohmann::json result = nlohmann::json::parse( raw_response.value() );

    REQUIRE( result.is_array() );

    return result;
  }

  void VerifyNotificationResult() { VerifyNotificationResult( raw_response ); }

  static void VerifyNotificationResult( std::optional<std::string>& raw_response )
  {
    if( raw_response.has_value() ) { std::cout << "Notification response: " << raw_response.value() << std::endl; }
    REQUIRE( !raw_response.has_value() );
  }

  nlohmann::json VerifyMethodError( int code, const std::string& message, const nlohmann::json& id )
  {
    nlohmann::json error = nlohmann::json::parse( raw_response.value() );
    return VerifyMethodError( code, message, id, error );
  }

  static nlohmann::json VerifyMethodError( int code, const std::string& message, const nlohmann::json& id, nlohmann::json& result )
  {
    REQUIRE( !result.contains( "result" ) );
    REQUIRE( result["jsonrpc"] == "2.0" );
    REQUIRE( result["id"] == id );
    REQUIRE( ( result.contains( "error" ) && result["error"].is_object() ) );
    REQUIRE( ( result["error"].contains( "code" ) && result["error"]["code"].is_number_integer() ) );
    REQUIRE( result["error"]["code"] == code );
    REQUIRE( ( result["error"].contains( "message" ) && result["error"]["message"].is_string() ) );
    REQUIRE( result["error"]["message"].get<std::string>().find( message ) != std::string::npos );

    return result["error"];
  }

private:
  JsonRpcServer&             handler;
  std::optional<std::string> raw_response;
};
