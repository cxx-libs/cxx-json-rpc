#include "doctest/doctest.h"

#include <cxx/jsonrpc/dispatcher.hpp>

static std::string procCache;
unsigned int       add_function( unsigned int a, unsigned int b ) { return a + b; }
void               some_procedure( const std::string& param ) { procCache = param; }

TEST_CASE( "add and invoke positional" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ) ) );
  CHECK( !d.Add( "some method", jsonrpc::GetHandle( &add_function ) ) );
  CHECK( jsonrpc::to_json( d.InvokeMethod( "some method", jsonrpc::json_arguments( { 11, 22 } ) ) ) == 33 );

  procCache = "";
  CHECK( d.Add( "some notification", jsonrpc::GetHandle( &some_procedure ) ) );
  CHECK( !d.Add( "some notification", jsonrpc::GetHandle( &some_procedure ) ) );
  d.InvokeNotification( "some notification", jsonrpc::json_arguments( { "some string" } ) );
  CHECK( procCache == "some string" );
}

TEST_CASE( "invoking supported named parameter" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ), { "a", "b" } ) );
  REQUIRE( jsonrpc::to_json( d.InvokeMethod( "some method", jsonrpc::json_arguments( { { "a", 11 }, { "b", 22 } } ) ) ) == 33 );

  procCache = "";
  CHECK( d.Add( "some notification", jsonrpc::GetHandle( &some_procedure ), { { "param" } } ) );
  nlohmann::json p = { { "param", "some string" } };
  d.InvokeNotification( "some notification", jsonrpc::json_arguments( p ) );
  CHECK( procCache == "some string" );
}

TEST_CASE( "invoking missing named parameter" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ), { "a", "b" } ) );
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { { "a", 11 }, { "xx", 22 } } ) ), "-32602: invalid parameter: missing named parameter \"b\"" );

  procCache = "";
  CHECK( d.Add( "some notification", jsonrpc::GetHandle( &some_procedure ), { { "param" } } ) );
  nlohmann::json p = { { "param2", "some string" } };
  REQUIRE_THROWS_WITH( d.InvokeNotification( "some notification", jsonrpc::json_arguments( p ) ), "-32602: invalid parameter: missing named parameter \"param\"" );
  CHECK( procCache.empty() );
}

TEST_CASE( "invoking wrong type namedparameter" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ), { "a", "b" } ) );
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { { "a", "asdfasdf" }, { "b", -7 } } ) ), "-32602: invalid parameter: must be unsigned integer, but is string for parameter 'a'" );
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { { "a", -10 }, { "b", -7 } } ) ), "-32602: invalid parameter: must be unsigned integer, but is integer for parameter 'a'" );
}

TEST_CASE( "error on invoking unsupported named parameter" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ) ) );
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { { "a", 11 }, { "b", 22 } } ) ), "-32602: invalid parameter: procedure doesn't support named parameter" );

  CHECK( d.Add( "some notification", jsonrpc::GetHandle( &some_procedure ) ) );
  nlohmann::json p = { { "param", "some string" } };
  REQUIRE_THROWS_WITH( d.InvokeNotification( "some notification", jsonrpc::json_arguments( p ) ), "-32602: invalid parameter: procedure doesn't support named parameter" );
}

TEST_CASE( "passing invalid literal as param" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ) ) );
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( true ) ), "-32600: invalid request: the 'params' field must be either an array or an object" );
}

TEST_CASE( "dispatching unknown procedures" )
{
  jsonrpc::Dispatcher d;
  REQUIRE_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { 1 } ) ), "-32601: method not found: some method" );
  REQUIRE_THROWS_WITH( d.InvokeNotification( "some notification", jsonrpc::json_arguments( { 1 } ) ), "-32601: notification not found: some notification" );
}

TEST_CASE( "invalid param types" )
{
  jsonrpc::Dispatcher d;
  CHECK( d.Add( "some method", jsonrpc::GetHandle( &add_function ) ) );
  CHECK_THROWS_WITH( d.InvokeMethod( "some method", jsonrpc::json_arguments( { "string1", "string2" } ) ), "-32602: invalid parameter: must be unsigned integer, but is string for parameter 0" );
}

// TODO: avoid signed, unsigned bool invocations
