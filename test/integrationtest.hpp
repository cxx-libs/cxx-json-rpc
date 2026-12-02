#pragma once

#include "../examples/inmemoryconnector.hpp"

#include <cxx/jsonrpc/client.hpp>
#include <cxx/jsonrpc/server.hpp>

struct IntegrationTest
{
  IntegrationTest() : rpcServer(), connector( rpcServer ), client( connector ) {}
  jsonrpc::JsonRpcServer rpcServer;
  InMemoryConnector      connector;
  jsonrpc::JsonRpcClient client;
};
