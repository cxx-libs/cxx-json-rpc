#include "function.hpp"
#include "warehouse.hpp"
#include "websocketconnector.hpp"

#include <iostream>

int main()
{
  jsonrpc::JsonRpcServer rpcServer;

  // Bindings
  WarehouseServer app;
  rpcServer.Add( "GetProduct", jsonrpc::GetHandle( &WarehouseServer::GetProduct, app, "get the product" ), { "id" } );
  rpcServer.Add( "AddProduct", jsonrpc::GetHandle( &WarehouseServer::AddProduct, app ), { "product" } );
  rpcServer.Add( "AllProducts", jsonrpc::GetHandle( &WarehouseServer::AllProducts, app ), {} );
  rpcServer.Add( "Notify", jsonrpc::GetHandle( &WarehouseServer::Notify, app ), { "a", "b" } );

  std::cout << rpcServer.getMethodList().dump( 2 ) << std::endl;
  std::cout << rpcServer.getNotificationList().dump( 2 ) << std::endl;
  std::cout << rpcServer.getProcedures().dump( 2 ) << std::endl;

  std::cout << "Running websocket example" << "\n";
  WebsocketServer WebsocketServer( rpcServer, "127.0.0.1", 8888 );
  std::cout << "Starting websocket server: " << std::boolalpha << WebsocketServer.start() << "\n";

  WebsocketClientConnector websocketClient( "127.0.0.1", 8888 );
  websocketClient.wait();
  WebsocketClientConnector websocketClient2( "127.0.0.1", 8888 );
  websocketClient2.wait();

  jsonrpc::JsonRpcClient client( websocketClient );
  WareHouseClient        appClient( client );

  jsonrpc::JsonRpcClient client2( websocketClient2 );
  WareHouseClient        appClient2( client2 );

  doWarehouseStuff( appClient );
  doWarehouseStuff2( appClient );

  doWarehouseStuff( appClient2 );
  doWarehouseStuff2( appClient2 );

  return 0;
}
