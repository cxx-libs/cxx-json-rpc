#pragma once
#include <cxx/jsonrpc/iclientconnector.hpp>
#include <cxx/jsonrpc/server.hpp>

//This class is server and client connector at the same time.
class InMemoryConnector : public jsonrpc::ISyncClientConnector
{
public:
  explicit InMemoryConnector( jsonrpc::JsonRpcServer& server ) : server( server ) {}
  std::optional<std::string> SendAndReceive( const std::string_view request ) override final { return server.HandleRequest( std::string( request ) ); }

private:
  jsonrpc::JsonRpcServer& server;
};
