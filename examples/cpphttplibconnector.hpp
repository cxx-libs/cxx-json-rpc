#pragma once

#include <cxx/jsonrpc/iclientconnector.hpp>
#include <cxx/jsonrpc/server.hpp>
#include <httplib.h>
#include <string>
#include <thread>

class CppHttpLibClientConnector : public jsonrpc::ISyncClientConnector
{
public:
  explicit CppHttpLibClientConnector( const std::string& host, const int port ) : httpClient( host.c_str(), port ) {}
  std::optional<std::string> SendAndReceive( const std::string_view request ) override final
  {
    auto res = httpClient.Post( "/jsonrpc", request.data(), "application/json" );
    if( res && res->status == 204 ) return std::nullopt;
    else if( res && res->status == 200 )
      return res->body;
    else
      throw jsonrpc::exception( -32003, "client connector error, received status != 200" );
  }

private:
  httplib::Client httpClient;
};

class CppHttpLibServerConnector
{
public:
  explicit CppHttpLibServerConnector( jsonrpc::JsonRpcServer& server, const int port ) : server( server ), port( port )
  {
    httpServer.Post( "/jsonrpc", [this]( const httplib::Request& req, httplib::Response& res ) { PostAction( req, res ); } );
  }

  virtual ~CppHttpLibServerConnector() { StopListening(); }

  bool StartListening()
  {
    thread = std::thread( [this]() { httpServer.listen( "localhost", port ); } );
    while( !httpServer.is_running() ) {}
    return true;
  }

  void StopListening()
  {
    if( httpServer.is_running() )
    {
      httpServer.stop();
      thread.join();
    }
  }

private:
  std::thread             thread;
  jsonrpc::JsonRpcServer& server;
  httplib::Server         httpServer;
  int                     port;

  void PostAction( const httplib::Request& req, httplib::Response& res )
  {
    auto response = server.HandleRequest( req.body );
    if( !response || !response.has_value() )
    {
      res.status = 204;
      return;
    }
    res.status = 200;
    res.set_content( response.value(), "application/json" );
  }
};
