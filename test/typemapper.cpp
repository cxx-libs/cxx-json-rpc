#include "doctest/doctest.h"
#include "types.h"

#include <array>
#include <cxx/jsonrpc/json.hpp>  // brings in procedure.hpp + nlohmann
#include <deque>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_map>
#include <utility>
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

// ---------------------------------------------------------------- helpers
// Wrap raw json into the opaque arguments type and unwrap the opaque result.
static nlohmann::json call( const jsonrpc::Method& m, const nlohmann::json& params )
{
  jsonrpc::json_arguments args( params );
  return jsonrpc::to_json( m( args ) );
}

static void notify_call( const jsonrpc::Notification& n, const nlohmann::json& params )
{
  jsonrpc::json_arguments args( params );
  n( args );
}

// Parse-from-string overloads (the old test passed raw strings to mh())
static nlohmann::json call( const jsonrpc::Method& m, const char* text ) { return call( m, nlohmann::json::parse( text ) ); }
static void           notify_call( const jsonrpc::Notification& n, const char* text ) { notify_call( n, nlohmann::json::parse( text ) ); }

TEST_CASE( "test function binding" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &add );
  CHECK( call( mh, R"([3, 4])" ) == 7 );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &notify );
  CHECK( notifyResult.empty() );
  notify_call( mh2, R"(["someone"])" );
  CHECK( notifyResult == "Hello world: someone" );
}

TEST_CASE( "test class member binding" )
{
  SomeClass       instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClass::add, instance );
  CHECK( call( mh, R"([3, 4])" ) == 7 );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &SomeClass::notify, instance );
  CHECK( notifyResult.empty() );
  notify_call( mh2, R"(["someone"])" );
  CHECK( notifyResult == "Hello world: someone" );
}

TEST_CASE( "test const class member binding" )
{
  SomeClassConst  instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClassConst::add, instance );
  CHECK( call( mh, R"([3, 4])" ) == 7 );
}

TEST_CASE( "test incorrect params" )
{
  SomeClass       instance;
  jsonrpc::Method mh = jsonrpc::GetHandle( &SomeClass::add, instance );
  REQUIRE_THROWS_WITH( call( mh, R"(["3", "4"])" ), "-32602: invalid parameter: must be integer, but is string for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([true, true])" ), "-32602: invalid parameter: must be integer, but is boolean for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([null, 3])" ), "-32602: invalid parameter: must be integer, but is null for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([{"a": true}, 3])" ), "-32602: invalid parameter: must be integer, but is object for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([[2,3], 3])" ), "-32602: invalid parameter: must be integer, but is array for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([3.4, 3])" ), "-32602: invalid parameter: must be integer, but is float for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([4])" ), "-32602: invalid parameter: expected 2 argument(s), but found 1" );
  REQUIRE_THROWS_WITH( call( mh, R"([5, 6, 5])" ), "-32602: invalid parameter: expected 2 argument(s), but found 3" );

  notifyResult              = "";
  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &SomeClass::notify, instance );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([33])" ), "-32602: invalid parameter: must be string, but is unsigned integer for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([-33])" ), "-32602: invalid parameter: must be string, but is integer for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"(["someone", "anotherone"])" ), "-32602: invalid parameter: expected 1 argument(s), but found 2" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([])" ), "-32602: invalid parameter: expected 1 argument(s), but found 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([true])" ), "-32602: invalid parameter: must be string, but is boolean for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([null])" ), "-32602: invalid parameter: must be string, but is null for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([3.4])" ), "-32602: invalid parameter: must be string, but is float for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([{"a": true}])" ), "-32602: invalid parameter: must be string, but is object for parameter 0" );
  REQUIRE_THROWS_WITH( notify_call( mh2, R"([["some string"]])" ), "-32602: invalid parameter: must be string, but is array for parameter 0" );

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
  nlohmann::json  j  = call( mh, R"([1])" );
  CHECK( j["id"] == "1" );
  CHECK( j["name"] == "some product" );
  CHECK( j["price"] == 22.5 );
  CHECK( j["category"] == category::order );

  j = call( mh, R"([2])" );
  CHECK( j["id"] == "2" );
  CHECK( j["name"] == "some product 2" );
  CHECK( j["price"] == 55.5 );
  CHECK( j["category"] == category::cash_carry );

  REQUIRE_THROWS_WITH( call( mh, R"([444])" ), "-50000: product not found" );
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
  CHECK( call( mh, params ) == "cash&carry" );
}

TEST_CASE( "test with custom params" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &add_products );
  catalog.clear();
  nlohmann::json params = R"([[{"id": "1", "price": 22.50, "name": "some product", "category": "order"}, {"id": "2", "price": 55.50, "name": "some product 2", "category": "cash_carry"}]])"_json;

  CHECK( call( mh, params ) == true );
  REQUIRE( catalog.size() == 2 );

  CHECK( catalog[0].id == "1" );
  CHECK( catalog[0].name == "some product" );
  CHECK( catalog[0].price == 22.5 );
  CHECK( catalog[0].cat == category::order );
  CHECK( catalog[1].id == "2" );
  CHECK( catalog[1].name == "some product 2" );
  CHECK( catalog[1].price == 55.5 );
  CHECK( catalog[1].cat == category::cash_carry );

  REQUIRE_THROWS_WITH( call( mh, R"([[{"id": "1", "price": 22.50}]])" ), "[json.exception.out_of_range.403] key 'name' not found" );
  REQUIRE_THROWS_WITH( call( mh, R"([{"id": "1", "price": 22.50}])" ), "-32602: invalid parameter: must be array, but is object for parameter 0" );
}

unsigned long unsigned_add( unsigned int a, int b ) { return a + b; }
unsigned long unsigned_add2( unsigned short a, short b ) { return a + b; }
float         float_add( float a, float b ) { return a + b; }

TEST_CASE( "test number range checking" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &unsigned_add );

  REQUIRE_THROWS_WITH( call( mh, R"([-3,3])" ), "-32602: invalid parameter: must be unsigned integer, but is integer for parameter 0" );
  REQUIRE_THROWS_WITH( call( mh, R"([null,3])" ), "-32602: invalid parameter: must be unsigned integer, but is null for parameter 0" );

  unsigned int max_us = std::numeric_limits<unsigned int>::max();
  unsigned int max_s  = std::numeric_limits<int>::max();
  CHECK( call( mh, nlohmann::json{ max_us, max_s } ) == max_us + max_s );
  REQUIRE_THROWS_WITH( call( mh, nlohmann::json{ max_us, max_us } ), "-32602: invalid parameter: exceeds value range of integer for parameter 1" );

  jsonrpc::Method mh2    = jsonrpc::GetHandle( &unsigned_add2 );
  unsigned short  max_su = std::numeric_limits<unsigned short>::max();
  unsigned short  max_ss = std::numeric_limits<short>::max();
  CHECK( call( mh2, nlohmann::json{ max_su, max_ss } ) == max_su + max_ss );
  REQUIRE_THROWS_WITH( call( mh2, nlohmann::json{ max_su, max_su } ), "-32602: invalid parameter: exceeds value range of integer for parameter 1" );
}

TEST_CASE( "test auto conversion of float to int passed to float method" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &float_add );
  CHECK( call( mh, R"([3,3])" ) == 6.0 );
  CHECK( call( mh, R"([3.0,3.0])" ) == 6.0 );
  CHECK( call( mh, R"([3.1,3.2])" ) == doctest::Approx( 6.3 ) );
}

nlohmann::json arbitrary_json( const nlohmann::json& value ) { return value; }

void arbitrary_json_notification( const nlohmann::json& value ) { to_string( value ); }

TEST_CASE( "test with arbitrary json parameter" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &arbitrary_json );
  CHECK( call( mh, R"([{"a": [1, 2, 3]}])" ) == R"({"a": [1, 2, 3]})"_json );
  CHECK( call( mh, R"([42])" ) == 42 );

  jsonrpc::Notification mh2 = jsonrpc::GetHandle( &arbitrary_json_notification );
  notify_call( mh2, R"([null])" );
}

// ---------------------------------------------------------------- complicated functions
static std::string describe( int a, unsigned b, double c, bool d, const std::string& e, const std::vector<int>& f, const std::map<std::string, int>& g, category h )
{
  int sf = 0, sg = 0;
  for( int x: f ) sf += x;
  for( const auto& kv: g ) sg += kv.second;
  return e + ":" + std::to_string( a ) + "," + std::to_string( b ) + "," + ( d ? "T" : "F" ) + "," + std::to_string( sf ) + "," + std::to_string( sg ) + "," + std::to_string( static_cast<int>( c ) ) + "," + enumToString( h );
}

static std::vector<std::vector<int>> transpose( const std::vector<std::vector<int>>& m )
{
  if( m.empty() ) return {};
  std::vector<std::vector<int>> r( m[0].size(), std::vector<int>( m.size() ) );
  for( std::size_t i = 0; i < m.size(); ++i )
    for( std::size_t j = 0; j < m[i].size(); ++j ) r[j][i] = m[i][j];
  return r;
}

static std::map<std::string, std::vector<Product>> group_by_name( const std::vector<Product>& ps )
{
  std::map<std::string, std::vector<Product>> r;
  for( const auto& p: ps ) r[p.name].push_back( p );
  return r;
}

static std::pair<int, std::string>          pair_swap( const std::pair<std::string, int>& p ) { return { p.second, p.first }; }
static std::tuple<int, std::string, double> tuple_inc( const std::tuple<int, std::string, double>& t ) { return { std::get<0>( t ) + 1, std::get<1>( t ) + "!", std::get<2>( t ) * 2 }; }
static std::array<int, 3>                   array_rev( const std::array<int, 3>& a ) { return { a[2], a[1], a[0] }; }
static std::set<int>                        to_set( const std::vector<int>& v ) { return { v.begin(), v.end() }; }
static std::deque<std::string>              deque_up( const std::deque<std::string>& d )
{
  std::deque<std::string> r;
  for( auto s: d )
  {
    for( auto& ch: s ) ch = static_cast<char>( std::toupper( static_cast<unsigned char>( ch ) ) );
    r.push_back( s );
  }
  return r;
}
static std::unordered_map<std::string, int> word_count( const std::vector<std::string>& words )
{
  std::unordered_map<std::string, int> r;
  for( const auto& w: words ) ++r[w];
  return r;
}
static std::vector<category> all_categories( const std::vector<category>& in ) { return in; }
static int                   sub( int a, int b ) { return a - b; }

class Counter
{
public:
  int  inc( int by ) { return n += by; }
  int  get() const { return n; }
  void reset() { n = 0; }
  void add_many( const std::vector<int>& v )
  {
    for( int x: v ) n += x;
  }
  int n{ 0 };
};

// ---------------------------------------------------------------- tests
TEST_CASE( "complex: eight mixed parameters" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &describe );
  CHECK( mh.arity() == 8 );

  CHECK( call( mh, R"([-1, 2, 3.5, true, "x", [1,2,3], {"k":4,"z":5}, "cash_carry"])" ) == "x:-1,2,T,6,9,3,cash&carry" );
  CHECK( call( mh, R"([0, 0, 0, false, "", [], {}, "order"])" ) == ":0,0,F,0,0,0,online-order" );

  REQUIRE_THROWS_WITH( call( mh, R"([-1, 2, 3.5, true, "x", [1,2,3], [], "order"])" ), "-32602: invalid parameter: must be object, but is array for parameter 6" );
  REQUIRE_THROWS_WITH( call( mh, R"([-1, 2, 3.5, "yes", "x", [1,2,3], {}, "order"])" ), "-32602: invalid parameter: must be boolean, but is string for parameter 3" );
  REQUIRE_THROWS_WITH( call( mh, R"([-1, 2, 3.5, true, "x", [1,2,3], {}])" ), "-32602: invalid parameter: expected 8 argument(s), but found 7" );
}

TEST_CASE( "complex: errors are reported for the first bad parameter (left to right)" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &describe );
  // parameter 1 (negative unsigned) and parameter 3 (string for bool) are both wrong
  REQUIRE_THROWS_WITH( call( mh, R"([1, -2, 3.5, "yes", "x", [], {}, "order"])" ), "-32602: invalid parameter: must be unsigned integer, but is integer for parameter 1" );
  // parameter 0 and 7 are both wrong
  REQUIRE_THROWS_WITH( call( mh, R"(["a", 2, 3.5, true, "x", [], {}, 5])" ), "-32602: invalid parameter: must be integer, but is string for parameter 0" );
}

TEST_CASE( "complex: nested containers" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &transpose );
  CHECK( call( mh, R"([[[1,2,3],[4,5,6]]])" ) == R"([[1,4],[2,5],[3,6]])"_json );
  CHECK( call( mh, R"([[]])" ) == R"([])"_json );
  REQUIRE_THROWS_WITH( call( mh, R"([{"a":1}])" ), "-32602: invalid parameter: must be array, but is object for parameter 0" );
  // element-level errors are raised by nlohmann during conversion, not by the top-level check
  CHECK_THROWS_AS( call( mh, R"([[["a","b"]]])" ), const nlohmann::json::exception& );
}

TEST_CASE( "complex: vector of structs to map of vectors of structs" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &group_by_name );
  nlohmann::json  in = R"([[
    {"id":"1","price":1.5,"name":"a","category":"order"},
    {"id":"2","price":2.5,"name":"b","category":"cash_carry"},
    {"id":"3","price":3.5,"name":"a","category":"cash_carry"}
  ]])"_json;

  nlohmann::json out = call( mh, in );
  REQUIRE( out.is_object() );
  CHECK( out.size() == 2 );
  REQUIRE( out["a"].size() == 2 );
  CHECK( out["a"][0]["id"] == "1" );
  CHECK( out["a"][1]["id"] == "3" );
  CHECK( out["a"][1]["category"] == category::cash_carry );
  CHECK( out["b"].size() == 1 );
  CHECK( call( mh, R"([[]])" ) == R"({})"_json );
}

TEST_CASE( "complex: pair, tuple, array" )
{
  jsonrpc::Method mp = jsonrpc::GetHandle( &pair_swap );
  CHECK( call( mp, R"([["abc", 7]])" ) == R"([7,"abc"])"_json );

  jsonrpc::Method mt = jsonrpc::GetHandle( &tuple_inc );
  CHECK( call( mt, R"([[1,"hi",2.5]])" ) == R"([2,"hi!",5.0])"_json );
  REQUIRE_THROWS_WITH( call( mt, R"([{"x":1}])" ), "-32602: invalid parameter: must be array, but is object for parameter 0" );

  jsonrpc::Method ma = jsonrpc::GetHandle( &array_rev );
  CHECK( call( ma, R"([[1,2,3]])" ) == R"([3,2,1])"_json );
}

TEST_CASE( "complex: set, deque, unordered_map" )
{
  jsonrpc::Method ms = jsonrpc::GetHandle( &to_set );
  CHECK( call( ms, R"([[3,1,2,1,3]])" ) == R"([1,2,3])"_json );

  jsonrpc::Method md = jsonrpc::GetHandle( &deque_up );
  CHECK( call( md, R"([["ab","cd"]])" ) == R"(["AB","CD"])"_json );

  jsonrpc::Method mw = jsonrpc::GetHandle( &word_count );
  nlohmann::json  r  = call( mw, R"([["a","b","a","c","a"]])" );
  CHECK( r["a"] == 3 );
  CHECK( r["b"] == 1 );
  CHECK( r["c"] == 1 );
}

TEST_CASE( "complex: vector of enums" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &all_categories );
  CHECK( call( mh, R"([["order","cash_carry","order"]])" ) == R"(["order","cash_carry","order"])"_json );
}

TEST_CASE( "complex: std::function and capturing lambda" )
{
  int                                         offset = 100;
  std::function<std::vector<int>( int, int )> range  = [offset]( int start, int n )
  {
    std::vector<int> v;
    for( int i = 0; i < n; ++i ) v.push_back( offset + start + i );
    return v;
  };
  jsonrpc::Method mh = jsonrpc::GetHandle( range );
  CHECK( call( mh, R"([5, 3])" ) == R"([105,106,107])"_json );
}

TEST_CASE( "complex: stateful instance bound by reference" )
{
  Counter               c;
  jsonrpc::Method       inc   = jsonrpc::GetHandle( &Counter::inc, c );
  jsonrpc::Method       get   = jsonrpc::GetHandle( &Counter::get, c );  // const member, zero params
  jsonrpc::Notification reset = jsonrpc::GetHandle( &Counter::reset, c );
  jsonrpc::Notification many  = jsonrpc::GetHandle( &Counter::add_many, c );

  CHECK( call( inc, R"([5])" ) == 5 );
  CHECK( call( inc, R"([7])" ) == 12 );
  CHECK( call( get, R"([])" ) == 12 );
  CHECK( c.n == 12 );

  notify_call( many, R"([[1,2,3]])" );
  CHECK( c.n == 18 );

  notify_call( reset, R"([])" );
  CHECK( c.n == 0 );

  REQUIRE_THROWS_WITH( call( get, R"([1])" ), "-32602: invalid parameter: expected 0 argument(s), but found 1" );
}

TEST_CASE( "complex: named parameters" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &sub );

  // object params on an unnamed procedure are rejected
  REQUIRE_THROWS_WITH( call( mh, R"({"a":3,"b":10})" ), "-32602: invalid parameter: procedure doesn't support named parameter" );

  mh.setParameterNames( { "a", "b" } );
  CHECK( call( mh, R"({"a":3,"b":10})" ) == -7 );
  CHECK( call( mh, R"({"b":10,"a":3})" ) == -7 );  // order in the object is irrelevant
  CHECK( call( mh, R"([3,10])" ) == -7 );          // positional still works

  REQUIRE_THROWS_WITH( call( mh, R"({"a":3})" ), "-32602: invalid parameter: missing named parameter \"b\"" );
  REQUIRE_THROWS_WITH( call( mh, R"({"a":1,"b":"x"})" ), "-32602: invalid parameter: must be integer, but is string for parameter 'b'" );
  REQUIRE_THROWS_WITH( call( mh, R"({"a":1,"b":2,"c":3})" ), "-32602: invalid parameter: expected 2 argument(s), but found 3" );

  CHECK_THROWS_AS( mh.setParameterNames( { "only_one" } ), const jsonrpc::exception& );
  CHECK_THROWS_AS( call( mh, "5" ), const jsonrpc::exception& );  // params must be array or object
}

TEST_CASE( "complex: parameter metadata" )
{
  jsonrpc::Method mh = jsonrpc::GetHandle( &describe, "describes things" );
  mh.setParameterNames( { "a", "b", "c", "d", "e", "f", "g", "h" } );

  CHECK( mh.getDescription() == "describes things" );
  const auto& ps = mh.getParameters();
  REQUIRE( ps.size() == 8 );
  CHECK( ps[0].getName() == "a" );
  CHECK( ps[0].getJSONType() == "integer" );
  CHECK( ps[1].getJSONType() == "unsigned integer" );
  CHECK( ps[2].getJSONType() == "float" );
  CHECK( ps[3].getJSONType() == "boolean" );
  CHECK( ps[4].getJSONType() == "string" );
  CHECK( ps[5].getJSONType() == "array" );
  CHECK( ps[6].getJSONType() == "object" );
  CHECK( ps[7].getJSONType() == "string" );  // enum
}
