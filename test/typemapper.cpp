#include "doctest/doctest.h"
#include "types.h"

#include <cxx/jsonrpc/typemapper.hpp>
#include <limits>

static std::string notifyResult = "";

int  add( int a, int b ) { return a + b; }
void notify( const std::string& hello ) { notifyResult = std::string( "Hello world: " ) + hello; }

class SomeClass
{
public:
  int  add( int a, int b ) { return a + b; }
  void notify( const std::string& hello ) { notifyResult = std::string( "Hello world: " ) + hello; }
};

class SomeClassConst
{
public:
  int  add( int a, int b ) const { return a + b; }
  void notify( const std::string& hello ) { notifyResult = std::string( "Hello world: " ) + hello; }
};

TEST_CASE( "test function binding" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &add );
  CHECK( mh( R"([3, 4])"_json ) == 7 );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &notify );
  CHECK( notifyResult.empty() );
  mh2( R"(["someone"])"_json );
  CHECK( notifyResult == "Hello world: someone" );
}

TEST_CASE( "test class member binding" )
{
  SomeClass       instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClass::add, instance );
  CHECK( mh( R"([3, 4])"_json ) == 7 );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &SomeClass::notify, instance );
  CHECK( notifyResult.empty() );
  mh2( R"(["someone"])"_json );
  CHECK( notifyResult == "Hello world: someone" );
}

TEST_CASE( "test const class member binding" )
{
  SomeClassConst  instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClassConst::add, instance );
  CHECK( mh( R"([3, 4])"_json ) == 7 );
}

TEST_CASE( "test incorrect params" )
{
  SomeClass       instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClass::add, instance );
  REQUIRE_THROWS_WITH( mh( R"(["3", "4"])"_json ), "-32602: invalid parameter: must be integer, but is string for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([true, true])"_json ), "-32602: invalid parameter: must be integer, but is boolean for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([null, 3])"_json ), "-32602: invalid parameter: must be integer, but is null for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([{"a": true}, 3])"_json ), "-32602: invalid parameter: must be integer, but is object for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([[2,3], 3])"_json ), "-32602: invalid parameter: must be integer, but is array for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([3.4, 3])"_json ), "-32602: invalid parameter: must be integer, but is float for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([4])"_json ), "-32602: invalid parameter: expected 2 argument(s), but found 1" );
  REQUIRE_THROWS_WITH( mh( R"([5, 6, 5])"_json ), "-32602: invalid parameter: expected 2 argument(s), but found 3" );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &SomeClass::notify, instance );
  REQUIRE_THROWS_WITH( mh2( R"([33])"_json ), "-32602: invalid parameter: must be string, but is unsigned integer for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"([-33])"_json ), "-32602: invalid parameter: must be string, but is integer for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"(["someone", "anotherone"])"_json ), "-32602: invalid parameter: expected 1 argument(s), but found 2" );
  REQUIRE_THROWS_WITH( mh2( R"([])"_json ), "-32602: invalid parameter: expected 1 argument(s), but found 0" );
  REQUIRE_THROWS_WITH( mh2( R"([true])"_json ), "-32602: invalid parameter: must be string, but is boolean for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"([null])"_json ), "-32602: invalid parameter: must be string, but is null for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"([3.4])"_json ), "-32602: invalid parameter: must be string, but is float for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"([{"a": true}])"_json ), "-32602: invalid parameter: must be string, but is object for parameter 0" );
  REQUIRE_THROWS_WITH( mh2( R"([["some string"]])"_json ), "-32602: invalid parameter: must be string, but is array for parameter 0" );

  CHECK( notifyResult.empty() );
}

Product get_product( int id )
{
  if( id == 1 )
  {
    Product p;
    p.id    = "1";
    p.price = 22.50;
    p.name  = "some product";
    p.cat   = category::order;
    return p;
  }
  else if( id == 2 )
  {
    Product p;
    p.id    = "2";
    p.price = 55.50;
    p.name  = "some product 2";
    p.cat   = category::cash_carry;
    return p;
  }
  throw jsonrpc::exception( -50000, "product not found" );
}

TEST_CASE( "test with custom struct return" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &get_product );
  nlohmann::json  j  = mh( R"([1])"_json );
  CHECK( j["id"] == "1" );
  CHECK( j["name"] == "some product" );
  CHECK( j["price"] == 22.5 );
  CHECK( j["category"] == category::order );

  j = mh( R"([2])"_json );
  CHECK( j["id"] == "2" );
  CHECK( j["name"] == "some product 2" );
  CHECK( j["price"] == 55.5 );
  CHECK( j["category"] == category::cash_carry );

  REQUIRE_THROWS_WITH( mh( R"([444])"_json ), "-50000: product not found" );
}

static std::vector<Product> catalog;
bool                        add_products( const std::vector<Product>& products )
{
  std::copy( products.begin(), products.end(), std::back_inserter( catalog ) );
  return true;
}

std::string enumToString( const category& category )
{
  switch( category )
  {
    case category::cash_carry: return "cash&carry";
    case category::order: return "online-order";
    default: return "unknown category";
  }
}

TEST_CASE( "test with enum as top level parameter" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &enumToString );

  nlohmann::json params = R"(["cash_carry"])"_json;
  CHECK( mh( params ) == "cash&carry" );
}

TEST_CASE( "test with custom params" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &add_products );
  catalog.clear();
  nlohmann::json params = R"([[{"id": "1", "price": 22.50, "name": "some product", "category": "order"}, {"id": "2", "price": 55.50, "name": "some product 2", "category": "cash_carry"}]])"_json;

  CHECK( mh( params ) == true );
  REQUIRE( catalog.size() == 2 );

  CHECK( catalog[0].id == "1" );
  CHECK( catalog[0].name == "some product" );
  CHECK( catalog[0].price == 22.5 );
  CHECK( catalog[0].cat == category::order );
  CHECK( catalog[1].id == "2" );
  CHECK( catalog[1].name == "some product 2" );
  CHECK( catalog[1].price == 55.5 );
  CHECK( catalog[1].cat == category::cash_carry );

  REQUIRE_THROWS_WITH( mh( R"([[{"id": "1", "price": 22.50}]])"_json ), "[json.exception.out_of_range.403] key 'name' not found" );
  REQUIRE_THROWS_WITH( mh( R"([{"id": "1", "price": 22.50}])"_json ), "-32602: invalid parameter: must be array, but is object for parameter 0" );
}

unsigned long unsigned_add( unsigned int a, int b ) { return a + b; }
unsigned long unsigned_add2( unsigned short a, short b ) { return a + b; }
float         float_add( float a, float b ) { return a + b; }

TEST_CASE( "test number range checking" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &unsigned_add );

  REQUIRE_THROWS_WITH( mh( R"([-3,3])"_json ), "-32602: invalid parameter: must be unsigned integer, but is integer for parameter 0" );
  REQUIRE_THROWS_WITH( mh( R"([null,3])"_json ), "-32602: invalid parameter: must be unsigned integer, but is null for parameter 0" );

  unsigned int max_us = std::numeric_limits<unsigned int>::max();
  unsigned int max_s  = std::numeric_limits<int>::max();
  CHECK( mh( { max_us, max_s } ) == max_us + max_s );
  REQUIRE_THROWS_WITH( mh( { max_us, max_us } ), "-32602: invalid parameter: exceeds value range of integer for parameter 1" );

  jsonrpc::Method mh2    = jsonrpc::GetHandle( &unsigned_add2 );
  unsigned short  max_su = std::numeric_limits<unsigned short>::max();
  unsigned short  max_ss = std::numeric_limits<short>::max();
  CHECK( mh2( { max_su, max_ss } ) == max_su + max_ss );
  REQUIRE_THROWS_WITH( mh2( { max_su, max_su } ), "-32602: invalid parameter: exceeds value range of integer for parameter 1" );
}

TEST_CASE( "test auto conversion of float to int passed to float method" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &float_add );
  CHECK( mh( R"([3,3])"_json ) == 6.0 );
  CHECK( mh( R"([3.0,3.0])"_json ) == 6.0 );
  CHECK( mh( R"([3.1,3.2])"_json ) == doctest::Approx( 6.3 ) );
}

nlohmann::json arbitrary_json( const nlohmann::json& value ) { return value; }

void arbitrary_json_notification( const nlohmann::json& value ) { to_string( value ); }
