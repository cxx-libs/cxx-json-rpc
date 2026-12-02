#pragma once
#include "warehouse/warehouse.hpp"
void doWarehouseStuff2( WareHouseClient& client ) { client.NotifySum( 41, 1 ); }

void doWarehouseStuff( WareHouseClient& client )
{
  Product p;
  p.id    = "0xff";
  p.price = 22.4;
  p.name  = "Product 1";
  p.cat   = category::cash_carry;
  std::cout << "Adding product: " << std::boolalpha << client.AddProduct( p ) << "\n";

  Product g;
  p.id    = "0x2f";
  p.price = 88.4;
  p.name  = "MyProduct";
  p.cat   = category::cash_carry;
  std::cout << "Adding product: " << std::boolalpha << client.AddProduct( p ) << "\n";

  Product p2 = client.GetProduct( "0xff" );
  std::cout << "Found product: " << p2.name << "\n";
  try
  {
    client.GetProduct( "0xff2" );
  }
  catch( const jsonrpc::exception& e )
  {
    std::cerr << "Error finding product: " << e.what() << "\n";
  }

  try
  {
    Product p3 = client.GetProduct( "0x2f" );
    std::cout << "Found product: " << p3.name << " at price : " << p3.price << "\n";
  }
  catch( const jsonrpc::exception& e )
  {
    std::cerr << "Error finding product: " << e.what() << "\n";
  }

  auto all = client.AllProducts();
  for( const auto& p: all ) { std::cout << p.name << std::endl; }
}
