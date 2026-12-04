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
  explicit json_arguments() noexcept {}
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

  value_kind kind( std::size_t i ) const override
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
  const nlohmann::json* m_ref;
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

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const nlohmann::json& params = nullptr )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.is_null() && ( params.is_array() || params.is_object() ) ) j["params"] = params;
  return j.dump();
}

using positional_parameter = std::vector<json_arguments>;
using named_parameter      = std::unordered_map<std::string, json_arguments>;

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const positional_parameter& params )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.empty() )
  {
    j["params"] = nlohmann::json::array();
    for( const auto& r: params ) j["params"].push_back( r.json() );
    //j["params"] = params.json();
  }
  return j.dump();
}

static inline std::string to_request( const std::optional<id_t>& id, const std::string_view name, const named_parameter& params )
{
  nlohmann::json j = { { "method", name }, { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  if( !params.empty() )
  {
    j["params"] = nlohmann::json::object();
    for( const auto& [key, value]: params ) j["params"][key] = value.json();
  }
  return j.dump();
}

static inline std::string to_error( const std::optional<id_t>& id, const std::int64_t code, const std::string_view name, const nlohmann::json& data = nullptr )
{
  nlohmann::json j = { { "jsonrpc", "2.0" } };
  if( id.has_value() )
  {
    if( std::get_if<std::int64_t>( &id.value() ) != nullptr ) j["id"] = std::get<std::int64_t>( id.value() );
    else
      j["id"] = std::get<std::string>( id.value() );
  }
  else
    j["id"] = nullptr;
  nlohmann::json error = { { "code", code }, { "message", name } };
  if( !data.is_null() ) error["data"] = data;
  j["error"] = error;
  return j.dump();
}

static inline std::string to_response( const id_t& id, const result& response )
{
  nlohmann::json id2{ nullptr };
  std::visit(
    [&id2]( const auto& v )
    {
      if constexpr( std::is_same_v<std::decay_t<decltype( v )>, std::string> ) id2 = v;
      else if constexpr( std::is_same_v<std::decay_t<decltype( v )>, std::int64_t> )
        id2 = v;
    },
    id );
  return nlohmann::json{ { "jsonrpc", "2.0" }, { "id", id2 }, { "result", to_json( response ) } }.dump();
}

}  // namespace jsonrpc
