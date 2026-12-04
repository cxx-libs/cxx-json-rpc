#pragma once

#include "cxx/jsonrpc/exception.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "error_code.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace jsonrpc
{
// ---------------------------------------------------------------- kinds
enum class value_kind
{
  null,
  object,
  array,
  string,
  boolean,
  integer,
  unsigned_integer,
  floating,
  discarded,
  unknown
};

constexpr std::string_view type_name( value_kind k ) noexcept
{
  switch( k )
  {
    case value_kind::null: return "null";
    case value_kind::object: return "object";
    case value_kind::array: return "array";
    case value_kind::string: return "string";
    case value_kind::boolean: return "boolean";
    case value_kind::integer: return "integer";
    case value_kind::unsigned_integer: return "unsigned integer";
    case value_kind::floating: return "float";
    case value_kind::discarded: return "discarded";
    default: return "unknown";
  }
}

template<typename T> [[nodiscard]] constexpr std::string_view cpp_type() noexcept
{
#if defined( __clang__ )
  constexpr std::string_view name{ __PRETTY_FUNCTION__ };
  constexpr std::string_view prefix{ "[T = " };
  constexpr std::string_view suffix{ "]" };

#elif defined( __GNUC__ )
  constexpr std::string_view name{ __PRETTY_FUNCTION__ };
  constexpr std::string_view prefix{ "[with T = " };
  constexpr std::string_view suffix{ ";" };

#elif defined( _MSC_VER )
  constexpr std::string_view name{ __FUNCSIG__ };
  constexpr std::string_view prefix{ "cpp_type<" };
  constexpr std::string_view suffix{ ">(void)" };
#endif

  constexpr std::size_t beg = name.find( prefix ) + prefix.size();
  constexpr std::size_t end = name.find( suffix, beg );

  return name.substr( beg, end - beg );
}

// ---------------------------------------------------------------- type mapping
template<typename T, typename = void> struct type_mapper
{
  static constexpr value_kind value = value_kind::object;
};
template<> struct type_mapper<void>
{
  static constexpr value_kind value = value_kind::null;
};
template<> struct type_mapper<bool>
{
  static constexpr value_kind value = value_kind::boolean;
};
template<> struct type_mapper<char>
{
  static constexpr value_kind value = value_kind::string;
};
template<> struct type_mapper<std::string>
{
  static constexpr value_kind value = value_kind::string;
};
template<typename T> struct type_mapper<T, std::enable_if_t<std::is_floating_point_v<T>>>
{
  static constexpr value_kind value = value_kind::floating;
};
template<typename T> struct type_mapper<T, std::enable_if_t<std::is_integral_v<T> && std::is_signed_v<T> && !std::is_same_v<T, char>>>
{
  static constexpr value_kind value = value_kind::integer;
};
template<typename T> struct type_mapper<T, std::enable_if_t<std::is_integral_v<T> && std::is_unsigned_v<T> && !std::is_same_v<T, bool>>>
{
  static constexpr value_kind value = value_kind::unsigned_integer;
};
template<typename T> struct type_mapper<T, std::enable_if_t<std::is_enum_v<T>>>
{
  static constexpr value_kind value = value_kind::string;
};
template<typename T> struct type_mapper<std::optional<T>> : type_mapper<T>
{
};
template<typename... Ts> struct type_mapper<std::variant<Ts...>>
{
  static constexpr value_kind value = value_kind::object;
};
template<typename A, typename B> struct type_mapper<std::pair<A, B>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename... Ts> struct type_mapper<std::tuple<Ts...>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename T> struct type_mapper<std::vector<T>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename T, std::size_t N> struct type_mapper<std::array<T, N>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename T> struct type_mapper<std::deque<T>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename T> struct type_mapper<std::set<T>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename T> struct type_mapper<std::unordered_set<T>>
{
  static constexpr value_kind value = value_kind::array;
};
template<typename K, typename V> struct type_mapper<std::map<K, V>>
{
  static constexpr value_kind value = value_kind::object;
};
template<typename K, typename V> struct type_mapper<std::unordered_map<K, V>>
{
  static constexpr value_kind value = value_kind::object;
};

// ---------------------------------------------------------------- param_t
class param_t
{
public:
  param_t() = default;
  template<typename T> static param_t from_type() noexcept { return param_t( cpp_type<T>(), type_mapper<std::decay_t<T>>::value ); }

  std::string_view   getType() const noexcept { return m_cpp_type; }
  std::string_view   getJSONType() const noexcept { return type_name( m_kind ); }
  const std::string& getName() const noexcept { return m_name; }
  void               setName( std::string name ) { m_name = std::move( name ); }

private:
  param_t( const std::string_view t, const value_kind k ) : m_cpp_type( t ), m_kind( k ) {}
  std::string      m_name;
  std::string_view m_cpp_type;
  value_kind       m_kind{ value_kind::unknown };
};

// ---------------------------------------------------------------- opaque request / result
// Implemented by the bridge (json_bridge.hpp). The header never sees the concrete type.
class arguments
{
public:
  virtual ~arguments()                                                                            = default;
  virtual bool                       is_null() const noexcept                                     = 0;
  virtual std::string                dump() const noexcept                                        = 0;
  virtual bool                       is_array() const noexcept                                    = 0;
  virtual bool                       is_object() const noexcept                                   = 0;
  virtual std::size_t                size() const noexcept                                        = 0;
  virtual bool                       contains( std::string_view name ) const                      = 0;
  virtual value_kind                 kind( std::size_t i ) const                                  = 0;
  virtual long long                  as_int64( std::size_t i ) const                              = 0;
  virtual unsigned long long         as_uint64( std::size_t i ) const                             = 0;
  virtual double                     as_double( std::size_t i ) const                             = 0;
  // Build a positional argument list from named parameters, in declaration order.
  virtual std::unique_ptr<arguments> to_positional( const std::vector<std::string>& names ) const = 0;
};

struct result_base
{
  virtual ~result_base() = default;
};
using result = std::unique_ptr<result_base>;

// Declared here, defined in json_bridge.hpp. Any TU that instantiates a GetHandle
// must include json_bridge.hpp, otherwise you get an undefined-reference at link time.
template<typename T> T      from_arguments( const arguments& a, std::size_t index );
template<typename T> result make_result( T&& value );

// ---------------------------------------------------------------- Procedure
template<typename ReturnType> class Procedure
{
public:
  using callable_t = std::function<ReturnType( const arguments& )>;

  Procedure( const Procedure& )                = delete;
  Procedure& operator=( const Procedure& )     = delete;
  Procedure( Procedure&& ) noexcept            = default;
  Procedure& operator=( Procedure&& ) noexcept = default;
  Procedure( Procedure&& procedure, const std::vector<std::string>& mapping ) : Procedure( std::move( procedure ) )
  {
    if( !mapping.empty() ) setParameterNames( mapping );
  }
  Procedure( callable_t f, std::vector<param_t> params, std::optional<std::string_view> description = std::nullopt ) : m_callable( std::move( f ) ), m_params( std::move( params ) ), m_description( description.value_or( std::string_view{} ) ) {}

  ReturnType operator()( const arguments& request ) const
  {
    try
    {
      std::unique_ptr<arguments> owned;
      const arguments*           args = &request;

      if( request.is_array() ) { testParameters( request.size() ); }
      else if( request.is_object() )
      {
        if( !m_isNamed ) throw exception( invalid_params, "invalid parameter: procedure doesn't support named parameter" );

        std::vector<std::string> names;
        names.reserve( m_params.size() );
        for( const auto& p: m_params )
        {
          if( !request.contains( p.getName() ) ) throw exception( invalid_params, "invalid parameter: missing named parameter \"" + p.getName() + "\"" );
          names.push_back( p.getName() );
        }
        testParameters( request.size() );
        owned = request.to_positional( names );
        args  = owned.get();
      }
      else
        throw exception( invalid_request, "invalid request: the 'params' field must be either an array or an object" );

      return m_callable( *args );
    }
    catch( const exception& e )
    {
      throw process_type_error( e );
    }
  }

  std::size_t                 arity() const noexcept { return m_params.size(); }
  const std::vector<param_t>& getParameters() const noexcept { return m_params; }
  std::string_view            getDescription() const noexcept { return m_description; }
  void                        setParameterNames( const std::vector<std::string>& names )
  {
    if( arity() != names.size() ) throw exception( server_error, "Callback arity (" + std::to_string( arity() ) + ") does not match mapping size (" + std::to_string( names.size() ) + ')' );
    m_isNamed = !names.empty();
    for( std::size_t i = 0; i < names.size(); ++i ) m_params[i].setName( names[i] );
  }

private:
  void testParameters( std::size_t n ) const
  {
    if( n != m_params.size() ) throw exception( invalid_params, "invalid parameter: expected " + std::to_string( m_params.size() ) + " argument(s), but found " + std::to_string( n ) );
  }

  exception process_type_error( const exception& e ) const
  {
    if( e.code() == invalid_params && !e.data().empty() )
    {
      const std::string_view d = e.data();
      std::size_t            idx{};
      std::from_chars( d.data(), d.data() + d.size(), idx );
      const std::string where = m_isNamed && idx < m_params.size() ? '\'' + m_params[idx].getName() + '\'' : std::string( d );
      return exception( e.code(), std::string( e.message() ) + " for parameter " + where );
    }
    return e;
  }

  callable_t           m_callable;
  std::vector<param_t> m_params;
  std::string          m_description;
  bool                 m_isNamed{ false };
};

using Method       = Procedure<result>;  // returns an opaque result
using Notification = Procedure<void>;

// ---------------------------------------------------------------- parameter checking
namespace detail
{
[[noreturn]] inline void bad_param( std::size_t i, std::string msg ) { throw exception( invalid_params, std::move( msg ), std::to_string( i ) ); }

template<typename T> void check_param_type( const arguments& a, std::size_t i )
{
  if constexpr( type_mapper<T>::value == value_kind::unknown ) return;
  constexpr value_kind expected = type_mapper<T>::value;
  const value_kind     actual   = a.kind( i );
  const auto           mismatch = [&] { bad_param( i, "invalid parameter: must be " + std::string( type_name( expected ) ) + ", but is " + std::string( type_name( actual ) ) ); };
  const auto           range    = [&] { bad_param( i, "invalid parameter: exceeds value range of " + std::string( type_name( expected ) ) ); };

  if constexpr( std::is_arithmetic_v<T> )
  {
    if( expected == value_kind::unsigned_integer && actual == value_kind::integer )
    {
      if( a.as_int64( i ) < 0 ) mismatch();
    }
    else if( expected == value_kind::integer && actual == value_kind::unsigned_integer )
    {
      if( a.as_uint64( i ) > static_cast<unsigned long long>( ( std::numeric_limits<T>::max )() ) ) range();
    }
    else if( expected == value_kind::floating && ( actual == value_kind::integer || actual == value_kind::unsigned_integer ) )
    {
      const double v = a.as_double( i );
      if( v > ( std::numeric_limits<T>::max )() || v < std::numeric_limits<T>::lowest() ) range();
    }
    else if( actual != expected )
      mismatch();
  }
  else if( actual != expected )
    mismatch();
}

template<typename T> T arg( const arguments& a, std::size_t i )
{
  check_param_type<T>( a, i );
  return from_arguments<T>( a, i );
}

template<typename... P> struct type_list
{
};

template<typename R, typename F, typename... P> auto make( F f, type_list<P...>, std::optional<std::string_view> desc )
{
  std::vector<param_t> params{ param_t::from_type<P>()... };

  auto call = [f = std::move( f )]<std::size_t... I>( const arguments& a, std::index_sequence<I...> ) -> R
  {
    ( check_param_type<std::decay_t<P>>( a, I ), ... );      // left-to-right, all checks first
    return f( from_arguments<std::decay_t<P>>( a, I )... );  // then convert and call
  };

  if constexpr( std::is_void_v<R> ) return Notification( [call]( const arguments& a ) { call( a, std::index_sequence_for<P...>{} ); }, std::move( params ), desc );
  else
    return Method( [call]( const arguments& a ) -> result { return make_result( call( a, std::index_sequence_for<P...>{} ) ); }, std::move( params ), desc );
}
}  // namespace detail

// ---------------------------------------------------------------- GetHandle
template<typename R, typename... P> auto GetHandle( R ( *f )( P... ), std::optional<std::string_view> d = std::nullopt ) { return detail::make<R>( f, detail::type_list<P...>{}, d ); }

template<typename R, typename... P> auto GetHandle( std::function<R( P... )> f, std::optional<std::string_view> d = std::nullopt ) { return detail::make<R>( std::move( f ), detail::type_list<P...>{}, d ); }

template<typename T, typename R, typename... P> auto GetHandle( R ( T::*m )( P... ), T& obj, std::optional<std::string_view> d = std::nullopt )
{
  return detail::make<R>( [&obj, m]( auto&&... a ) -> R { return ( obj.*m )( std::forward<decltype( a )>( a )... ); }, detail::type_list<P...>{}, d );
}

template<typename T, typename R, typename... P> auto GetHandle( R ( T::*m )( P... ) const, const T& obj, std::optional<std::string_view> d = std::nullopt )
{
  return detail::make<R>( [&obj, m]( auto&&... a ) -> R { return ( obj.*m )( std::forward<decltype( a )>( a )... ); }, detail::type_list<P...>{}, d );
}

}  // namespace jsonrpc
