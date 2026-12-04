#include "function.hpp"
#include "services.hpp"
#include "warehouse.hpp"
#include "websocketconnector.hpp"

#include <cmath>
#include <iostream>
#include <set>
#include <thread>
#include <vector>

constexpr const char* host = "127.0.0.1";
constexpr int         port = 8888;

// ====================================================================== tiny test harness
static int g_pass = 0, g_fail = 0;

static void check( bool ok, const std::string& what )
{
  ok ? ++g_pass : ++g_fail;
  std::cout << ( ok ? "  [ ok ] " : "  [FAIL] " ) << what << "\n";
}
static bool near( double a, double b ) { return std::fabs( a - b ) < 1e-9; }

template<typename F> static void expectRpcError( long long expected, const std::string& what, F&& f )
{
  try
  {
    f();
    check( false, what + " (no exception thrown)" );
  }
  catch( const jsonrpc::exception& e )
  {
    check( static_cast<long long>( e.code() ) == expected, what + " -> " + e.what() );
  }
  catch( const std::exception& e )
  {
    check( false, what + " (unexpected exception: " + e.what() + ")" );
  }
}

// returns the "error.data" payload of a failing call, or null
template<typename F> static nlohmann::json errorData( F&& f )
{
  try
  {
    f();
  }
  catch( const jsonrpc::exception& e )
  {
    const std::string d( e.data() );
    return d.empty() ? nlohmann::json( nullptr ) : nlohmann::json::parse( d, nullptr, false );
  }
  return nullptr;
}

static Order makeOrder( const std::string& customer, std::vector<OrderLine> lines )
{
  Order o;
  o.customer = customer;
  o.shipping = { "1 Main Street", "Lyon" };
  o.lines    = std::move( lines );
  return o;
}

// ====================================================================== client demos
void doCalculatorStuff( CalculatorClient& c )
{
  std::cout << "-- calculator\n";
  check( near( c.add( 1.5, 2.25 ), 3.75 ), "add(1.5, 2.25) == 3.75" );
  check( near( c.addNamed( 1, 2 ), 3 ), "add with named parameters" );
  check( near( c.divide( 10, 4 ), 2.5 ), "divide(10, 4) == 2.5" );
  expectRpcError( code::division_by_zero, "divide(1, 0) raises -50001", [&] { c.divide( 1, 0 ); } );
  nlohmann::json data = errorData( [&] { c.divide( 7, 0 ); } );
  check( data.is_object() && data.value( "dividend", 0.0 ) == 7.0, "error.data carries the dividend: " + data.dump() );

  check( c.factorial( 0 ) == 1ULL, "0! == 1" );
  check( c.factorial( 20 ) == 2432902008176640000ULL, "20! fits in 64 bits (uint64 round trip)" );
  expectRpcError( code::overflow, "21! raises -50002", [&] { c.factorial( 21 ); } );

  Stats s = c.stats( { 2, 4, 4, 4, 5, 5, 7, 9 } );
  check( s.count == 8 && near( s.mean, 5 ) && near( s.stddev, 2 ) && near( s.min, 2 ) && near( s.max, 9 ), "stats of the classic data set" );
  expectRpcError( code::empty_input, "stats({}) raises -50003", [&] { c.stats( {} ); } );

  Matrix r = c.multiply( { { 1, 2, 3 }, { 4, 5, 6 } }, { { 7, 8 }, { 9, 10 }, { 11, 12 } } );
  check( r == Matrix{ { 58, 64 }, { 139, 154 } }, "2x3 * 3x2 matrix product (nested containers)" );
  expectRpcError( code::dimension_mismatch, "mismatched matrices raise -50004", [&] { c.multiply( { { 1, 2 } }, { { 1, 2 } } ); } );

  std::vector<double> big( 10000 );
  std::iota( big.begin(), big.end(), 1.0 );
  Stats bs = c.stats( big );
  check( bs.count == 10000 && near( bs.mean, 5000.5 ), "10000 doubles in a single request" );
}

void doOrderStuff( OrderClient& o )
{
  std::cout << "-- orders\n";
  o.clear();
  check( o.count() == 0, "clear (notification) then count == 0" );

  const int a = o.place( makeOrder( "alice", { { "apple", 3, 0.5 }, { "pear", 2, 0.75 } } ) );
  const int b = o.place( makeOrder( "bob", { { "melon", 1, 4.0 } } ) );
  const int c = o.place( makeOrder( "alice", { { "fig", 10, 0.2 } } ) );
  check( a < b && b < c, "server assigns increasing ids" );

  Order got = o.get( a );
  check( got.customer == "alice" && got.lines.size() == 2 && got.shipping.city == "Lyon" && got.status == Status::pending, "nested struct round trip" );
  check( near( o.total( a ), 3.0 ), "total(a) == 3.0" );
  check( o.list( Status::pending ).size() == 3, "three pending orders" );

  check( o.setStatus( a, Status::paid ), "pending -> paid" );
  check( o.setStatus( a, Status::shipped ), "paid -> shipped" );
  check( o.list( Status::shipped ).size() == 1, "one shipped order" );
  expectRpcError( code::bad_transition, "shipped -> pending is refused", [&] { o.setStatus( a, Status::pending ); } );

  o.cancel( b );  // notification
  check( o.get( b ).status == Status::cancelled, "cancel (notification) took effect" );
  expectRpcError( code::bad_transition, "cancelled orders are frozen", [&] { o.setStatus( b, Status::paid ); } );

  auto revenue = o.revenueByCustomer();
  check( revenue.size() == 1 && near( revenue["alice"], 5.0 ), "revenue ignores cancelled orders (map<string,double>)" );
  check( o.count() == 3, "count includes cancelled orders" );

  expectRpcError( code::order_not_found, "get(99999) raises -50010", [&] { o.get( 99999 ); } );
  nlohmann::json d = errorData( [&] { o.get( 99999 ); } );
  check( d.is_object() && d.value( "id", 0 ) == 99999, "error.data carries the id: " + d.dump() );
  expectRpcError( code::empty_order, "empty order is refused", [&] { o.place( makeOrder( "nobody", {} ) ); } );
}

void doEventLogStuff( EventLogClient& log )
{
  std::cout << "-- event log\n";
  log.clear();
  log.record( Level::debug, "first" );
  log.record( Level::info, "second" );
  log.record( Level::error, "third" );
  check( log.count() == 3, "three entries recorded through notifications" );
  auto e = log.entries();
  check( e.size() == 3 && e[0] == "[debug] first" && e[2] == "[error] third", "enum parameters arrive intact" );
}

void doToolsStuff( ToolsClient& t )
{
  std::cout << "-- tools\n";
  check( t.join( { "a", "b", "c" }, "-" ) == "a-b-c", "join" );
  auto wc = t.wordCount( "to be or not to be" );
  check( wc["to"] == 2 && wc["be"] == 2 && wc["or"] == 1 && wc.size() == 4, "wordCount (map<string,int>)" );
  check( t.repeat( "ab", 3 ) == "ababab", "repeat with unsigned parameter" );

  nlohmann::json doc = { { "name", "x" }, { "list", { 1, 2.5, "three", nullptr, true } }, { "nested", { { "k", { { "deep", nlohmann::json::array() } } } } } };
  check( t.echo( doc ) == doc, "echo round trips arbitrary json" );
  check( t.kindOf( nlohmann::json( nullptr ) ) == "null", "kindOf(null)" );
  check( t.kindOf( nlohmann::json( 42 ) ) == "number", "kindOf(42)" );
  check( t.kindOf( doc ) == "object", "kindOf(object)" );

  nlohmann::json merged = t.merge( { { "a", 1 }, { "b", { { "c", 2 } } } }, { { "b", { { "c", nullptr }, { "d", 4 } } }, { "e", 5 } } );
  check( merged == nlohmann::json{ { "a", 1 }, { "b", { { "d", 4 } } }, { "e", 5 } }, "merge patch: " + merged.dump() );

  check( t.range( 5, 3 ) == std::vector<int>{ 105, 106, 107 }, "capturing lambda bound through std::function" );

  nlohmann::json bigArray = nlohmann::json::array();
  for( int i = 0; i < 1000; ++i ) bigArray.push_back( i );
  nlohmann::json back = t.echo( nlohmann::json{ { "values", bigArray } } );
  check( back["values"].size() == 1000, "1000-element array echoed back" );
}

// several independent connections hammering the same stateful service
void doConcurrentOrders( int threads, int each )
{
  std::cout << "-- concurrent clients (" << threads << " x " << each << " orders)\n";
  std::size_t before = 0;
  {
    WebsocketClientConnector c( host, port );
    c.wait();
    jsonrpc::JsonRpcClient cl( c );
    before = OrderClient( cl ).count();
  }

  std::vector<std::vector<int>> ids( threads );
  std::vector<std::string>      errors( threads );
  std::vector<std::thread>      pool;
  for( int t = 0; t < threads; ++t )
    pool.emplace_back(
      [&, t]
      {
        try
        {
          WebsocketClientConnector c( host, port );
          c.wait();
          jsonrpc::JsonRpcClient cl( c );
          OrderClient            oc( cl );
          for( int i = 0; i < each; ++i ) ids[t].push_back( oc.place( makeOrder( "worker" + std::to_string( t ), { { "sku", 1, 1.0 } } ) ) );
        }
        catch( const std::exception& e )
        {
          errors[t] = e.what();
        }
      } );
  for( auto& th: pool ) th.join();

  std::set<int> unique;
  bool          clean = true;
  for( int t = 0; t < threads; ++t )
  {
    clean = clean && errors[t].empty();
    unique.insert( ids[t].begin(), ids[t].end() );
  }
  std::size_t after = 0;
  {
    WebsocketClientConnector c( host, port );
    c.wait();
    jsonrpc::JsonRpcClient cl( c );
    after = OrderClient( cl ).count();
  }
  check( clean, "no client reported an error" );
  check( unique.size() == static_cast<std::size_t>( threads * each ), "every id is unique" );
  check( after == before + static_cast<std::size_t>( threads * each ), "server count matches" );
}

// ====================================================================== raw protocol tests
static nlohmann::json raw( jsonrpc::JsonRpcServer& s, const std::string& request )
{
  auto r = s.HandleRequest( request );
  if( !r ) return nullptr;
  return nlohmann::json::parse( *r, nullptr, false );  // discarded() when the server emitted invalid JSON
}
static std::string rq( const nlohmann::json& id, const std::string& method, const nlohmann::json& params )
{
  nlohmann::json j = { { "jsonrpc", "2.0" }, { "id", id }, { "method", method }, { "params", params } };
  return j.dump();
}
static std::string notif( const std::string& method, const nlohmann::json& params )
{
  nlohmann::json j = { { "jsonrpc", "2.0" }, { "method", method }, { "params", params } };
  return j.dump();
}
static void expectResult( jsonrpc::JsonRpcServer& s, const std::string& what, const std::string& request, const nlohmann::json& expected )
{
  nlohmann::json r = raw( s, request );
  check( r.is_object() && r.contains( "result" ) && r["result"] == expected, what + ( r.is_object() ? "" : " -> got " + r.dump() ) );
}
static void expectError( jsonrpc::JsonRpcServer& s, const std::string& what, const std::string& request, long long code, const std::string& text = "" )
{
  nlohmann::json r  = raw( s, request );
  bool           ok = r.is_object() && r.contains( "error" ) && r["error"].value( "code", 0LL ) == code;
  if( ok && !text.empty() ) ok = r["error"].value( "message", std::string() ).find( text ) != std::string::npos;
  check( ok, what + ( ok ? "" : " -> got " + r.dump() ) );
}

void doProtocolTests( jsonrpc::JsonRpcServer& s )
{
  std::cout << "-- protocol (direct HandleRequest)\n";
  const nlohmann::json two = nlohmann::json::array( { 1, 2 } );

  expectResult( s, "positional params", rq( 1, "CalcAdd", two ), 3 );
  expectResult( s, "named params", rq( 2, "CalcAdd", { { "a", 1 }, { "b", 2 } } ), 3 );
  expectResult( s, "named params, any order", rq( 3, "CalcAdd", { { "b", 2 }, { "a", 1 } } ), 3 );
  {
    nlohmann::json r = raw( s, rq( "abc", "CalcAdd", two ) );
    check( r.is_object() && r.value( "id", nlohmann::json() ) == "abc", "string ids are echoed back" );
  }

  expectError( s, "unknown method", rq( 1, "Nope", two ), -32601 );
  {
    nlohmann::json r = raw( s, "{not json" );
    check( r.is_object() && r["error"].value( "code", 0 ) == -32700 && r["id"].is_null(), "parse error, id null" );
  }
  expectError( s, "missing jsonrpc field", R"({"id":1,"method":"CalcAdd","params":[1,2]})", -32600 );
  expectError( s, "params must be array or object", R"({"jsonrpc":"2.0","id":1,"method":"CalcAdd","params":5})", -32600 );
  expectError( s, "empty batch", "[]", -32600 );
  expectError( s, "scalar request", "42", -32600 );

  expectError( s, "too few arguments", rq( 1, "CalcAdd", nlohmann::json::array( { 1 } ) ), -32602, "expected 2 argument(s), but found 1" );
  expectError( s, "wrong type, positional", rq( 1, "CalcAdd", nlohmann::json::array( { "x", 1 } ) ), -32602, "must be float, but is string" );
  expectError( s, "wrong type, named", rq( 1, "CalcAdd", { { "a", "x" }, { "b", 1 } } ), -32602, "for parameter 'a'" );
  expectError( s, "missing named parameter", rq( 1, "CalcAdd", { { "a", 1 } } ), -32602, "missing named parameter" );
  expectError( s, "extra named parameter", rq( 1, "CalcAdd", { { "a", 1 }, { "b", 2 }, { "c", 3 } } ), -32602, "expected 2 argument(s), but found 3" );
  expectError( s, "object params on a procedure without names", rq( 1, "RawAdd", { { "a", 1 }, { "b", 2 } } ), -32602, "doesn't support named parameter" );
  expectResult( s, "procedure without names still takes arrays", rq( 1, "RawAdd", two ), 3 );
  expectError( s, "value outside int range", rq( 1, "GetOrder", nlohmann::json::array( { 3000000000LL } ) ), -32602, "exceeds value range" );
  expectError( s, "negative number for unsigned", rq( 1, "CalcFactorial", nlohmann::json::array( { -1 } ) ), -32602, "must be unsigned integer, but is integer" );

  {
    nlohmann::json r = raw( s, rq( 1, "CalcDivide", nlohmann::json::array( { 1, 0 } ) ) );
    check( r.is_object() && r["error"].value( "code", 0 ) == code::division_by_zero && r["error"].contains( "data" ) && r["error"]["data"].value( "dividend", 0.0 ) == 1.0, "application error with data: " + r.dump() );
  }
  expectError( s, "std::exception becomes internal error", rq( 1, "Crash", nlohmann::json::array() ), -32603, "boom" );
  {
    nlohmann::json r = raw( s, rq( 1, "PlaceOrder", nlohmann::json::array( { nlohmann::json{ { "customer", "x" } } } ) ) );
    check( r.is_object() && r.contains( "error" ), "struct with missing fields is rejected: " + r.dump() );
  }

  check( !s.HandleRequest( "" ).has_value(), "empty input gets no response" );
  check( !s.HandleRequest( notif( "LogEvent", nlohmann::json::array( { "info", "raw" } ) ) ).has_value(), "notification gets no response" );
  check( !s.HandleRequest( notif( "CrashNotify", nlohmann::json::array() ) ).has_value(), "throwing notification is swallowed" );
  expectResult( s, "server still alive afterwards", rq( 9, "CalcAdd", two ), 3 );

  {  // batch with a success, a failure, and an invalid request
    nlohmann::json batch = nlohmann::json::array( { nlohmann::json::parse( rq( 1, "CalcAdd", two ) ), nlohmann::json::parse( rq( 2, "Nope", two ) ), nlohmann::json{ { "foo", 1 } } } );
    nlohmann::json r     = raw( s, batch.dump() );
    check( r.is_array() && r.size() == 3 && r[0].value( "result", 0 ) == 3 && r[1]["error"].value( "code", 0 ) == -32601 && r[2]["error"].value( "code", 0 ) == -32600, "batch: result + unknown method + invalid request" );
  }
  {
    nlohmann::json batch = nlohmann::json::array( { nlohmann::json::parse( notif( "LogEvent", nlohmann::json::array( { "info", "a" } ) ) ), nlohmann::json::parse( notif( "LogEvent", nlohmann::json::array( { "info", "b" } ) ) ) } );
    check( !s.HandleRequest( batch.dump() ).has_value(), "batch of only notifications gets no response" );
  }
  {  // KNOWN BUG in JsonRpcServer::HandleBatchRequest: a notification after a request leaves a stray comma
    nlohmann::json batch = nlohmann::json::array( { nlohmann::json::parse( rq( 1, "CalcAdd", two ) ), nlohmann::json::parse( notif( "LogEvent", nlohmann::json::array( { "info", "c" } ) ) ) } );
    nlohmann::json r     = raw( s, batch.dump() );
    check( r.is_array() && r.size() == 1, "batch: request followed by a notification yields valid json" + std::string( r.is_discarded() ? " (server returned invalid JSON)" : "" ) );
  }

  check( !s.Add( "rpc.hello", jsonrpc::GetHandle( &rawAdd ) ), "names starting with rpc. are reserved" );
}

// ====================================================================== server + clients
int main()
{
  jsonrpc::JsonRpcServer rpcServer;

  // Services: GetHandle binds by reference, so these must outlive the server.
  WarehouseServer app;
  Calculator      calc;
  OrderService    orders;
  EventLog        events;

  int                                         base  = 100;
  std::function<std::vector<int>( int, int )> range = [base]( int start, int n )
  {
    std::vector<int> v;
    for( int i = 0; i < n; ++i ) v.push_back( base + start + i );
    return v;
  };

  // ---- warehouse (unchanged)
  rpcServer.Add( "GetProduct", jsonrpc::GetHandle( &WarehouseServer::GetProduct, app, "get the product" ), { "id" } );
  rpcServer.Add( "AddProduct", jsonrpc::GetHandle( &WarehouseServer::AddProduct, app ), { "product" } );
  rpcServer.Add( "AllProducts", jsonrpc::GetHandle( &WarehouseServer::AllProducts, app ), {} );
  rpcServer.Add( "Notify", jsonrpc::GetHandle( &WarehouseServer::Notify, app ), { "a", "b" } );

  // ---- calculator (const members, custom errors with data)
  rpcServer.Add( "CalcAdd", jsonrpc::GetHandle( &Calculator::add, calc, "adds two numbers" ), { "a", "b" } );
  rpcServer.Add( "CalcDivide", jsonrpc::GetHandle( &Calculator::divide, calc, "divides a by b" ), { "a", "b" } );
  rpcServer.Add( "CalcFactorial", jsonrpc::GetHandle( &Calculator::factorial, calc, "n! for n <= 20" ), { "n" } );
  rpcServer.Add( "CalcStats", jsonrpc::GetHandle( &Calculator::stats, calc, "count/mean/stddev/min/max" ), { "values" } );
  rpcServer.Add( "CalcMultiply", jsonrpc::GetHandle( &Calculator::multiply, calc, "matrix product" ), { "a", "b" } );

  // ---- orders (stateful, nested structs, enums, notifications)
  rpcServer.Add( "PlaceOrder", jsonrpc::GetHandle( &OrderService::place, orders ), { "order" } );
  rpcServer.Add( "GetOrder", jsonrpc::GetHandle( &OrderService::get, orders ), { "id" } );
  rpcServer.Add( "ListOrders", jsonrpc::GetHandle( &OrderService::list, orders ), { "status" } );
  rpcServer.Add( "SetOrderStatus", jsonrpc::GetHandle( &OrderService::setStatus, orders ), { "id", "status" } );
  rpcServer.Add( "OrderTotal", jsonrpc::GetHandle( &OrderService::total, orders ), { "id" } );
  rpcServer.Add( "RevenueByCustomer", jsonrpc::GetHandle( &OrderService::revenueByCustomer, orders ), {} );
  rpcServer.Add( "OrderCount", jsonrpc::GetHandle( &OrderService::count, orders ), {} );
  rpcServer.Add( "CancelOrder", jsonrpc::GetHandle( &OrderService::cancel, orders ), { "id" } );
  rpcServer.Add( "ClearOrders", jsonrpc::GetHandle( &OrderService::clear, orders ), {} );

  // ---- event log (notifications with enum parameters)
  rpcServer.Add( "LogEvent", jsonrpc::GetHandle( &EventLog::record, events ), { "level", "message" } );
  rpcServer.Add( "LogEntries", jsonrpc::GetHandle( &EventLog::entries, events ), {} );
  rpcServer.Add( "LogCount", jsonrpc::GetHandle( &EventLog::count, events ), {} );
  rpcServer.Add( "LogClear", jsonrpc::GetHandle( &EventLog::clear, events ), {} );

  // ---- free functions, raw json, std::function
  rpcServer.Add( "Join", jsonrpc::GetHandle( &join ), { "parts", "separator" } );
  rpcServer.Add( "WordCount", jsonrpc::GetHandle( &wordCount ), { "text" } );
  rpcServer.Add( "Repeat", jsonrpc::GetHandle( &repeat ), { "text", "times" } );
  rpcServer.Add( "Echo", jsonrpc::GetHandle( &echo ), { "value" } );
  rpcServer.Add( "KindOf", jsonrpc::GetHandle( &kindOf ), { "value" } );
  rpcServer.Add( "Merge", jsonrpc::GetHandle( &mergeJson, "RFC 7386 merge patch" ), { "base", "patch" } );
  rpcServer.Add( "Range", jsonrpc::GetHandle( range, "capturing lambda" ), { "start", "count" } );

  // ---- edge cases for the protocol tests
  rpcServer.Add( "RawAdd", jsonrpc::GetHandle( &rawAdd ) );  // no parameter names
  rpcServer.Add( "Crash", jsonrpc::GetHandle( &crash ), {} );
  rpcServer.Add( "CrashNotify", jsonrpc::GetHandle( &crashNotify ), {} );

  std::cout << nlohmann::json::parse( rpcServer.getMethodList() ).dump() << std::endl;
  std::cout << nlohmann::json::parse( rpcServer.getNotificationList() ).dump() << std::endl;
  std::cout << nlohmann::json::parse( rpcServer.getProcedures() ).dump() << std::endl;

  std::cout << "Running websocket example" << "\n";
  WebsocketServer WebsocketServer( rpcServer, host, port );
  std::cout << "Starting websocket server: " << std::boolalpha << WebsocketServer.start() << "\n";

  WebsocketClientConnector websocketClient( host, port );
  websocketClient.wait();
  WebsocketClientConnector websocketClient2( host, port );
  websocketClient2.wait();

  jsonrpc::JsonRpcClient client( websocketClient );
  WareHouseClient        appClient( client );
  CalculatorClient       calcClient( client );
  OrderClient            orderClient( client );
  EventLogClient         logClient( client );
  ToolsClient            toolsClient( client );

  jsonrpc::JsonRpcClient client2( websocketClient2 );
  WareHouseClient        appClient2( client2 );
  OrderClient            orderClient2( client2 );
  EventLogClient         logClient2( client2 );

  std::cout << "\n===== client 1 =====\n";
  doWarehouseStuff( appClient );
  doWarehouseStuff2( appClient );
  doCalculatorStuff( calcClient );
  doOrderStuff( orderClient );
  doEventLogStuff( logClient );
  doToolsStuff( toolsClient );

  std::cout << "\n===== client 2 (same server state) =====\n";
  doWarehouseStuff( appClient2 );
  doWarehouseStuff2( appClient2 );
  check( orderClient2.count() == 3, "client 2 sees the orders client 1 placed" );
  check( orderClient2.get( 1 ).customer == "alice", "client 2 reads order 1" );
  check( logClient2.count() == 3, "client 2 sees client 1's log entries" );

  std::cout << "\n===== concurrency =====\n";
  doConcurrentOrders( 4, 25 );

  std::cout << "\n===== protocol =====\n";
  doProtocolTests( rpcServer );

  std::cout << "\n" << g_pass << " passed, " << g_fail << " failed\n";
  return g_fail == 0 ? 0 : 1;
}
