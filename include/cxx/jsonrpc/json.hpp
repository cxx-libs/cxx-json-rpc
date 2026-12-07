#pragma once
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"
#include "cxx/jsonrpc/typemapper.hpp"

#include <iostream>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace jsonrpc
{

template<> struct type_mapper<nlohmann::json>
{
  static constexpr value_kind value = value_kind::unknown;
};

class json_arguments final : public arguments
{
public:
  explicit json_arguments() noexcept : m_ref( &m_own ) {}
  explicit json_arguments( const nlohmann::json& j ) noexcept : m_ref( &j ) {}
  explicit json_arguments( nlohmann::json&& j ) : m_own( std::move( j ) ), m_ref( &m_own ) {}
  template<typename T> json_arguments( T&& value ) : m_own( std::forward<T>( value ) ), m_ref( &m_own ) {}
  json_arguments( const json_arguments& other ) : m_own( other.m_own ), m_ref( other.m_ref == &other.m_own ? &m_own : other.m_ref ) {}
  json_arguments( json_arguments&& other ) noexcept : m_own( std::move( other.m_own ) ), m_ref( other.m_ref == &other.m_own ? &m_own : other.m_ref ) {}

  json_arguments& operator=( const json_arguments& ) = delete;
  json_arguments& operator=( json_arguments&& )      = delete;

  const nlohmann::json& json() const noexcept { return *m_ref; }

  bool               is_array() const noexcept override { return m_ref->is_array(); }
  bool               is_null() const noexcept override { return m_ref->is_null(); }
  std::string        dump() const noexcept override { return m_ref->dump(); }
  bool               is_object() const noexcept override { return m_ref->is_object(); }
  std::size_t        size() const noexcept override { return m_ref->size(); }
  bool               contains( std::string_view n ) const override { return m_ref->contains( std::string( n ) ); }
  long long          as_int64( std::size_t i ) const override { return ( *m_ref )[i].get<long long>(); }
  unsigned long long as_uint64( std::size_t i ) const override { return ( *m_ref )[i].get<unsigned long long>(); }
  double             as_double( std::size_t i ) const override { return ( *m_ref )[i].get<double>(); }

  value_kind kind( const std::size_t i ) const override
  {
    using vt = nlohmann::json::value_t;
    switch( ( *m_ref )[i].type() )
    {
      case vt::null: return value_kind::null;
      case vt::object: return value_kind::object;
      case vt::array: return value_kind::array;
      case vt::string: return value_kind::string;
      case vt::boolean: return value_kind::boolean;
      case vt::number_integer: return value_kind::integer;
      case vt::number_unsigned: return value_kind::unsigned_integer;
      case vt::number_float: return value_kind::floating;
      case vt::discarded: return value_kind::discarded;
      default: return value_kind::unknown;
    }
  }

  std::unique_ptr<arguments> to_positional( const std::vector<std::string>& names ) const override
  {
    auto arr = nlohmann::json::array();
    for( const auto& n: names ) arr.push_back( ( *m_ref )[n] );
    return std::make_unique<json_arguments>( std::move( arr ) );
  }

private:
  nlohmann::json        m_own;
  const nlohmann::json* m_ref{ nullptr };
};

struct json_result final : result_base
{
  explicit json_result( nlohmann::json j ) : value( std::move( j ) ) {}
  nlohmann::json value;
};

// Definitions of the functions declared in procedure.hpp
template<typename T> T from_arguments( const arguments& a, std::size_t i ) { return static_cast<const json_arguments&>( a ).json()[i].template get<T>(); }

template<typename T> result make_result( T&& v ) { return std::make_unique<json_result>( nlohmann::json( std::forward<T>( v ) ) ); }

// Server-side helper: turn a Method's result back into json.
inline nlohmann::json to_json( const result& r ) { return static_cast<const json_result&>( *r ).value; }

using positional_parameter = std::vector<json_arguments>;
using named_parameter      = std::unordered_map<std::string, json_arguments>;

static std::string escape_json_string( std::string_view s )
{
  static constexpr char hex[] = "0123456789abcdef";
  std::string           out;
  out.reserve( s.size() + 2 );
  out += '"';
  for( const unsigned char c: s )
  {
    switch( c )
    {
      case '"': out += R"(\")"; break;
      case '\\': out += R"(\\)"; break;
      case '\b': out += R"(\b)"; break;
      case '\f': out += R"(\f)"; break;
      case '\n': out += R"(\n)"; break;
      case '\r': out += R"(\r)"; break;
      case '\t': out += R"(\t)"; break;
      default:
        if( c < 0x20 )
        {
          out += R"(\u00)";
          out += hex[c >> 4];
          out += hex[c & 0x0f];
        }
        else
          out += static_cast<char>( c );
    }
  }
  out += '"';
  return out;
}

static inline std::string to_json_string( const std::optional<id_t>& id )
{
  if( !id.has_value() ) return "null";
  return std::visit(
    []( const auto& v ) -> std::string
    {
      using T = std::decay_t<decltype( v )>;
      if constexpr( std::is_same_v<T, std::string> ) return escape_json_string( v );
      else if constexpr( std::is_same_v<T, std::int64_t> )
        return std::to_string( v );
    },
    id.value() );
}

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const positional_parameter& params )
{
  std::string result = R"({"method":)" + escape_json_string( name ) + R"(,"jsonrpc":"2.0")";
  if( id.has_value() ) { result += R"(,"id":)" + to_json_string( id ); }
  if( !params.empty() )
  {
    result += R"(,"params":[)";
    bool first{ true };
    for( const auto& r: params )
    {
      if( !first ) result += ',';
      result += r.dump();
      first = false;
    }
    result += ']';
  }
  result += '}';
  return result;
}

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const named_parameter& params )
{
  std::string result = R"({"method":)" + escape_json_string( name ) + R"(,"jsonrpc":"2.0")";
  if( id.has_value() ) { result += R"(,"id":)" + to_json_string( id ); }
  if( !params.empty() )
  {
    result += R"(,"params":{)";
    bool first = true;
    for( const auto& [key, value]: params )
    {
      if( !first ) result += ',';
      result += escape_json_string( key );
      result += ':';
      result += value.dump();
      first = false;
    }
    result += '}';
  }
  result += '}';
  return result;
}

static inline std::string to_error( const std::optional<id_t>& id, const std::int64_t code, const std::string_view name, const json_arguments& data = json_arguments() )
{
  std::string result = R"({"jsonrpc":"2.0","id":)" + to_json_string( id ) + R"(,"error":{"code":)" + std::to_string( code ) + R"(,"message":)" + escape_json_string( name );
  if( !data.is_null() )
  {
    result += R"(,"data":)";
    result += data.dump();
  }
  result += "}}";
  return result;
}

static inline std::string to_response( const id_t& id, const result& response ) { return R"({"id":)" + to_json_string( id ) + R"(,"jsonrpc":"2.0","result":)" + to_json( response ).dump() + R"(})"; }

}  // namespace jsonrpc
