#include "function.hpp"
#include "inmemoryconnector.hpp"
#include "warehouse.hpp"

#include <cxx/jsonrpc/server.hpp>
#include <iostream>
int main()
{
  jsonrpc::JsonRpcServer rpcServer;

  // Bindings
  WarehouseServer app;
  rpcServer.Add( "GetProduct", jsonrpc::GetHandle( &WarehouseServer::GetProduct, app ), { "id" } );
  rpcServer.Add( "AddProduct", jsonrpc::GetHandle( &WarehouseServer::AddProduct, app ), { "product" } );
  rpcServer.Add( "AllProducts", jsonrpc::GetHandle( &WarehouseServer::AllProducts, app ), {} );
  rpcServer.Add( "Notify", jsonrpc::GetHandle( &WarehouseServer::Notify, app ), { "a", "b" } );

  std::cout << "Running in-memory example" << "\n";
  InMemoryConnector      inMemoryConnector( rpcServer );
  jsonrpc::JsonRpcClient client( inMemoryConnector );
  WareHouseClient        appClient( client );

  doWarehouseStuff( appClient );
  doWarehouseStuff2( appClient );

  return 0;
}
