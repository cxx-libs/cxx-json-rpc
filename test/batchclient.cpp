#include "doctest/doctest.h"
#include "testclientconnector.hpp"

#include <cxx/jsonrpc/client.hpp>

TEST_CASE( "batchresponse" )
{
  nlohmann::json    j{ { { "jsonrpc", "2.0" }, { "id", "1" }, { "result", "someresultstring" } },
                       { { "jsonrpc", "2.0" }, { "id", "2" }, { "result", 33 } },
                       { { "jsonrpc", "2.0" }, { "id", "3" }, { "error", { { "code", -111 }, { "message", "the error message" } } } },
                       { { "jsonrpc", "2.0" }, { "id", nullptr }, { "error", { { "code", -112 }, { "message", "Error" } } } },
                       3 };
  jsonrpc::Response br( j.dump(), jsonrpc::Response::type::batch );

  CHECK( br.has_errors() );
  CHECK( br.get<std::string>( "1" ) == "someresultstring" );
  REQUIRE_THROWS_WITH( br.get<std::string>( 1 ), "-32700: no result found for id 1" );
  CHECK( br.get<int>( "2" ) == 33 );
  REQUIRE_THROWS_WITH( br.get<int>( "1" ), "-32700: invalid return type: [json.exception.type_error.302] type must be number, but is string" );
  REQUIRE_THROWS_WITH( br.get<std::string>( "3" ), "-111: the error message" );
  //REQUIRE_THROWS_WITH(br.get<std::string>(nullptr), "-32700: no result found for id null");

  CHECK( br.null_id_error_count() == 2 );
  CHECK( br.total_count() == 5 );

  try
  {
    br.get<int>( "3" );
  }
  catch( const jsonrpc::exception& e )
  {
    CHECK( e.code() == -111 );
    CHECK( e.message() == "the error message" );
  }

  std::vector<jsonrpc::error> errors = br.null_id_errors();
  CHECK( errors[0].code() == -112 );
  CHECK( errors[0].message() == "Error" );
  CHECK( errors[0].data().is_null() == true );

  CHECK( errors[1].code() == -32603 );
  CHECK( errors[1].message() == "The 'jsonrpc' key is either missing or its value is invalid (expected '2.0')." );
  CHECK( errors[1].data().json() == 3 );
}

TEST_CASE( "batchrequest" )
{
  jsonrpc::BatchRequest br;
  TestClientConnector   c;
  nlohmann::json        request = nlohmann::json::parse( br.AddMethodCall( 1, "some_method1", { "value1" } )
                                                           .AddMethodCall( "1", "some_method1", { "value1" } )
                                                           .AddNamedMethodCall( 2, "some_method2", { { "param1", "value1" } } )
                                                           .AddNamedMethodCall( "2", "some_method2", { { "param1", "value1" } } )
                                                           .AddNotificationCall( "some_notification1", { "value2" } )
                                                           .AddNamedNotificationCall( "some_notification2", { { "param2", "value2" } } )() );

  CHECK( request.is_array() );
  CHECK( request.size() == 6 );
  c.SendAndReceive( request[0].dump() );
  c.VerifyMethodRequest( "some_method1", 1 );
  c.SendAndReceive( request[1].dump() );
  c.VerifyMethodRequest( "some_method1", "1" );
  c.SendAndReceive( request[2].dump() );
  c.VerifyMethodRequest( "some_method2", 2 );
  c.SendAndReceive( request[3].dump() );
  c.VerifyMethodRequest( "some_method2", "2" );
  c.SendAndReceive( request[4].dump() );
  c.VerifyNotificationRequest( "some_notification1" );
  c.SendAndReceive( request[5].dump() );
  c.VerifyNotificationRequest( "some_notification2" );
}

TEST_CASE( "batchclient" )
{
  TestClientConnector    c;
  jsonrpc::JsonRpcClient client( c );
  c.SetBatchResult( { TestClientConnector::BuildResult( "result1", 1 ), TestClientConnector::BuildResult( 33, 2 ) } );

  jsonrpc::BatchRequest r;
  r.AddMethodCall( 1, "some_method", { "value1" } );
  r.AddMethodCall( 2, "some_method", { "value2" } );
  jsonrpc::Response response = client.BatchCall( r );
  CHECK( response.get<std::string>( 1 ) == "result1" );
  CHECK( response.get<int>( 2 ) == 33 );

  c.SetBatchResult( "{}" );
  CHECK_THROWS_WITH( client.BatchCall( r ), "-32700: invalid JSON response from server: expected array" );
  c.SetBatchResult( "something" );
  CHECK_THROWS_WITH( client.BatchCall( r ), "-32700: invalid JSON response from server: expected array" );
}
