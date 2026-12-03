#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cxx/jsonrpc/client.hpp>
#include <cxx/jsonrpc/exception.hpp>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <numeric>
#include <string>
#include <vector>

// ============================================================ application error codes
namespace code
{
constexpr int division_by_zero   = -50001;
constexpr int overflow           = -50002;
constexpr int empty_input        = -50003;
constexpr int dimension_mismatch = -50004;
constexpr int order_not_found    = -50010;
constexpr int empty_order        = -50011;
constexpr int bad_transition     = -50012;
}  // namespace code

// ============================================================ types
enum class Status
{
  pending,
  paid,
  shipped,
  cancelled
};
NLOHMANN_JSON_SERIALIZE_ENUM( Status, { { Status::pending, "pending" }, { Status::paid, "paid" }, { Status::shipped, "shipped" }, { Status::cancelled, "cancelled" } } )

enum class Level
{
  debug,
  info,
  error
};
NLOHMANN_JSON_SERIALIZE_ENUM( Level, { { Level::debug, "debug" }, { Level::info, "info" }, { Level::error, "error" } } )

struct Address
{
  std::string street;
  std::string city;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE( Address, street, city )

struct OrderLine
{
  std::string sku;
  int         quantity{ 0 };
  double      unit_price{ 0.0 };
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE( OrderLine, sku, quantity, unit_price )

struct Order
{
  int                    id{ 0 };
  std::string            customer;
  Address                shipping;
  std::vector<OrderLine> lines;
  Status                 status{ Status::pending };
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE( Order, id, customer, shipping, lines, status )

struct Stats
{
  std::size_t count{ 0 };
  double      mean{ 0 }, stddev{ 0 }, min{ 0 }, max{ 0 };
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE( Stats, count, mean, stddev, min, max )

using Matrix = std::vector<std::vector<double>>;

// ============================================================ server side: stateless, const-only
class Calculator
{
public:
  double add( double a, double b ) const { return a + b; }

  double divide( double a, double b ) const
  {
    // the third argument is a JSON string, forwarded as "error.data"
    if( b == 0.0 ) throw jsonrpc::exception( code::division_by_zero, "division by zero", nlohmann::json{ { "dividend", a } }.dump() );
    return a / b;
  }

  unsigned long long factorial( unsigned n ) const
  {
    if( n > 20 ) throw jsonrpc::exception( code::overflow, "factorial overflows 64 bits for n=" + std::to_string( n ) );
    unsigned long long r = 1;
    for( unsigned i = 2; i <= n; ++i ) r *= i;
    return r;
  }

  Stats stats( const std::vector<double>& v ) const
  {
    if( v.empty() ) throw jsonrpc::exception( code::empty_input, "empty input" );
    Stats s;
    s.count   = v.size();
    s.mean    = std::accumulate( v.begin(), v.end(), 0.0 ) / static_cast<double>( v.size() );
    double sq = 0;
    for( double x: v ) sq += ( x - s.mean ) * ( x - s.mean );
    s.stddev = std::sqrt( sq / static_cast<double>( v.size() ) );  // population std deviation
    s.min    = *std::min_element( v.begin(), v.end() );
    s.max    = *std::max_element( v.begin(), v.end() );
    return s;
  }

  Matrix multiply( const Matrix& a, const Matrix& b ) const
  {
    if( a.empty() || b.empty() || a[0].size() != b.size() ) throw jsonrpc::exception( code::dimension_mismatch, "dimension mismatch" );
    Matrix r( a.size(), std::vector<double>( b[0].size(), 0.0 ) );
    for( std::size_t i = 0; i < a.size(); ++i )
      for( std::size_t j = 0; j < b[0].size(); ++j )
        for( std::size_t k = 0; k < b.size(); ++k ) r[i][j] += a[i][k] * b[k][j];
    return r;
  }
};

// ============================================================ server side: stateful, thread-safe
// Websocket callbacks run on one thread per connection, so shared services need their own locking.
class OrderService
{
public:
  int place( const Order& o )
  {
    if( o.lines.empty() ) throw jsonrpc::exception( code::empty_order, "order has no lines" );
    std::lock_guard<std::mutex> lock( m_mutex );
    Order                       c = o;
    c.id                          = m_next++;
    c.status                      = Status::pending;
    m_orders.emplace( c.id, c );
    return c.id;
  }

  Order get( int id ) const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    return locate( id );
  }

  std::vector<Order> list( Status s ) const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    std::vector<Order>          r;
    for( const auto& [id, o]: m_orders )
      if( o.status == s ) r.push_back( o );
    return r;
  }

  bool setStatus( int id, Status s )
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    Order&                      o       = locate( id );
    const bool                  allowed = o.status == Status::cancelled ? false : ( s == Status::cancelled ? o.status != Status::shipped : static_cast<int>( s ) > static_cast<int>( o.status ) );
    if( !allowed ) throw jsonrpc::exception( code::bad_transition, "cannot change status from " + name( o.status ) + " to " + name( s ) );
    o.status = s;
    return true;
  }

  double total( int id ) const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    return sum( locate( id ) );
  }

  std::map<std::string, double> revenueByCustomer() const
  {
    std::lock_guard<std::mutex>   lock( m_mutex );
    std::map<std::string, double> r;
    for( const auto& [id, o]: m_orders )
      if( o.status != Status::cancelled ) r[o.customer] += sum( o );
    return r;
  }

  std::size_t count() const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_orders.size();
  }

  // notifications: no result, so errors can only be ignored
  void cancel( int id )
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    auto                        it = m_orders.find( id );
    if( it != m_orders.end() && it->second.status != Status::shipped ) it->second.status = Status::cancelled;
  }
  void clear()
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    m_orders.clear();
  }

private:
  static std::string name( Status s ) { return nlohmann::json( s ).get<std::string>(); }
  static double      sum( const Order& o )
  {
    double t = 0;
    for( const auto& l: o.lines ) t += l.quantity * l.unit_price;
    return t;
  }
  Order& locate( int id ) const  // caller holds the lock
  {
    auto it = m_orders.find( id );
    if( it == m_orders.end() ) throw jsonrpc::exception( code::order_not_found, "order " + std::to_string( id ) + " not found", nlohmann::json{ { "id", id } }.dump() );
    return const_cast<Order&>( it->second );
  }

  mutable std::mutex   m_mutex;
  std::map<int, Order> m_orders;
  int                  m_next{ 1 };
};

class EventLog
{
public:
  void record( Level l, const std::string& message )
  {
    static const char*          names[] = { "debug", "info", "error" };
    std::lock_guard<std::mutex> lock( m_mutex );
    m_lines.push_back( std::string( "[" ) + names[static_cast<int>( l )] + "] " + message );
  }
  std::vector<std::string> entries() const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_lines;
  }
  std::size_t count() const
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_lines.size();
  }
  void clear()
  {
    std::lock_guard<std::mutex> lock( m_mutex );
    m_lines.clear();
  }

private:
  mutable std::mutex       m_mutex;
  std::vector<std::string> m_lines;
};

// ============================================================ server side: free functions
inline std::string join( const std::vector<std::string>& parts, const std::string& sep )
{
  std::string r;
  for( std::size_t i = 0; i < parts.size(); ++i ) r += ( i ? sep : std::string() ) + parts[i];
  return r;
}

inline std::map<std::string, int> wordCount( const std::string& text )
{
  std::map<std::string, int> r;
  std::string                w;
  for( char c: text + " " )
  {
    if( c == ' ' )
    {
      if( !w.empty() ) ++r[w];
      w.clear();
    }
    else
      w += c;
  }
  return r;
}

inline std::string repeat( const std::string& text, unsigned times )
{
  std::string r;
  for( unsigned i = 0; i < times; ++i ) r += text;
  return r;
}

// raw json parameters and results (accepted for any json kind)
inline nlohmann::json echo( const nlohmann::json& v ) { return v; }
inline std::string    kindOf( const nlohmann::json& v ) { return v.type_name(); }
inline nlohmann::json mergeJson( const nlohmann::json& base, const nlohmann::json& patch )
{
  nlohmann::json r = base;
  r.merge_patch( patch );  // RFC 7386
  return r;
}

inline double rawAdd( double a, double b ) { return a + b; }                         // registered WITHOUT parameter names
inline int    crash() { throw std::runtime_error( "boom" ); }                        // non-rpc exception -> internal error
inline void   crashNotify() { throw std::runtime_error( "boom in notification" ); }  // must be swallowed

// ============================================================ client side
class ClientBase
{
public:
  explicit ClientBase( jsonrpc::JsonRpcClient& c ) : client( c ) {}

protected:
  static std::int64_t     next() { return ++s_id; }
  jsonrpc::JsonRpcClient& client;

private:
  inline static std::atomic<std::int64_t> s_id{ 0 };
};

class CalculatorClient : public ClientBase
{
public:
  using ClientBase::ClientBase;
  double             add( double a, double b ) { return client.CallMethod<double>( next(), "CalcAdd", { a, b } ); }
  // ASSUMPTION: named_parameter can be built from { { "key", value }, ... }. Adjust to your type if not.
  double             addNamed( double a, double b ) { return client.CallMethodNamed<double>( next(), "CalcAdd", { { "a", a }, { "b", b } } ); }
  double             divide( double a, double b ) { return client.CallMethod<double>( next(), "CalcDivide", { a, b } ); }
  unsigned long long factorial( unsigned n ) { return client.CallMethod<unsigned long long>( next(), "CalcFactorial", { n } ); }
  Stats              stats( const std::vector<double>& v ) { return client.CallMethod<Stats>( next(), "CalcStats", { v } ); }
  Matrix             multiply( const Matrix& a, const Matrix& b ) { return client.CallMethod<Matrix>( next(), "CalcMultiply", { a, b } ); }
};

class OrderClient : public ClientBase
{
public:
  using ClientBase::ClientBase;
  int                           place( const Order& o ) { return client.CallMethod<int>( next(), "PlaceOrder", { o } ); }
  Order                         get( int id ) { return client.CallMethod<Order>( next(), "GetOrder", { id } ); }
  std::vector<Order>            list( Status s ) { return client.CallMethod<std::vector<Order>>( next(), "ListOrders", { s } ); }
  bool                          setStatus( int id, Status s ) { return client.CallMethod<bool>( next(), "SetOrderStatus", { id, s } ); }
  double                        total( int id ) { return client.CallMethod<double>( next(), "OrderTotal", { id } ); }
  std::map<std::string, double> revenueByCustomer() { return client.CallMethod<std::map<std::string, double>>( next(), "RevenueByCustomer" ); }
  std::size_t                   count() { return client.CallMethod<std::size_t>( next(), "OrderCount" ); }
  void                          cancel( int id ) { client.CallNotification( "CancelOrder", { id } ); }
  void                          clear() { client.CallNotification( "ClearOrders" ); }
};

class EventLogClient : public ClientBase
{
public:
  using ClientBase::ClientBase;
  void                     record( Level l, const std::string& m ) { client.CallNotification( "LogEvent", { l, m } ); }
  std::vector<std::string> entries() { return client.CallMethod<std::vector<std::string>>( next(), "LogEntries" ); }
  std::size_t              count() { return client.CallMethod<std::size_t>( next(), "LogCount" ); }
  void                     clear() { client.CallNotification( "LogClear" ); }
};

class ToolsClient : public ClientBase
{
public:
  using ClientBase::ClientBase;
  std::string                join( const std::vector<std::string>& p, const std::string& sep ) { return client.CallMethod<std::string>( next(), "Join", { p, sep } ); }
  std::map<std::string, int> wordCount( const std::string& t ) { return client.CallMethod<std::map<std::string, int>>( next(), "WordCount", { t } ); }
  std::string                repeat( const std::string& t, unsigned n ) { return client.CallMethod<std::string>( next(), "Repeat", { t, n } ); }
  nlohmann::json             echo( const nlohmann::json& v ) { return client.CallMethod<nlohmann::json>( next(), "Echo", { v } ); }
  std::string                kindOf( const nlohmann::json& v ) { return client.CallMethod<std::string>( next(), "KindOf", { v } ); }
  nlohmann::json             merge( const nlohmann::json& a, const nlohmann::json& b ) { return client.CallMethod<nlohmann::json>( next(), "Merge", { a, b } ); }
  std::vector<int>           range( int start, int n ) { return client.CallMethod<std::vector<int>>( next(), "Range", { start, n } ); }
};
