#pragma once
#include "types.h"

#include <cxx/jsonrpc/client.hpp>
#include <iostream>
#include <map>
#include <string>
#include <vector>

class WarehouseServer
{
public:
  WarehouseServer() : products() {}

  bool                 AddProduct( const Product& p );
  const Product&       GetProduct( const std::string& id ) const;
  std::vector<Product> AllProducts();

  void Notify( const int a, const int b ) { std::cout << "**Notify function is launched on server : a(" << a << "-" << b << ")=" << a - b << "**" << std::endl; }

private:
  std::map<std::string, Product> products;
};

class WareHouseClient
{
public:
  explicit WareHouseClient( jsonrpc::JsonRpcClient& client ) : client( client ) {}
  bool AddProduct( const Product& p ) { return client.CallMethod<bool>( 1, "AddProduct", { p } ); }

  void                 NotifySum( const int a, const int b ) { client.CallNotification( "Notify", { a, b } ); }
  Product              GetProduct( const std::string& id ) { return client.CallMethod<Product>( 5, "GetProduct", { id } ); }
  std::vector<Product> AllProducts() { return client.CallMethod<std::vector<Product>>( 7, "AllProducts", {} ); }

private:
  jsonrpc::JsonRpcClient& client;
};
