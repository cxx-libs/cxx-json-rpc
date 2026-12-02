#include "cpphttplibconnector.hpp"
#include "function.hpp"
#include "warehouse.hpp"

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
  std::cout << "Running http example" << "\n";
  CppHttpLibServerConnector httpServer( rpcServer, 8484 );
  std::cout << "Starting http server: " << std::boolalpha << httpServer.StartListening() << "\n";

  CppHttpLibClientConnector httpClient( "localhost", 8484 );
  jsonrpc::JsonRpcClient    client( httpClient );
  WareHouseClient           appClient( client );

  doWarehouseStuff( appClient );
  doWarehouseStuff2( appClient );

  return 0;
}
