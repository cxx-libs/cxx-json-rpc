#pragma once
#include "cxx/jsonrpc/error_code.hpp"
#include "cxx/jsonrpc/export.hpp"

#include <exception>
#include <string>
#include <string_view>

namespace jsonrpc
{

class exception : public std::exception
{
public:
  CXX_JSONRPC_API exception( const int code, const std::string_view message ) : m_code( code ), m_message( message ) {}
  CXX_JSONRPC_API exception( const int code, const std::string_view message, const std::string_view data ) : m_code( code ), m_message( message ), m_data( data ) {}

  CXX_JSONRPC_API error_type type() const
  {
    if( m_code >= -32603 && m_code <= -32600 ) return static_cast<error_type>( m_code );
    if( m_code >= -32099 && m_code <= -32000 ) return server_error;
    if( m_code == -32700 ) return parse_error;
    return invalid;
  }

  CXX_JSONRPC_API int   code() const { return m_code; }
  CXX_JSONRPC_API const std::string_view message() const { return m_message; }
  CXX_JSONRPC_API const std::string_view data() const { return m_data; }

  CXX_JSONRPC_API const char* what() const noexcept override
  {
    try
    {
      m_err = std::to_string( m_code ) + ": " + m_message + ( !m_data.empty() ? std::string( ", data: " ) + m_data : "" );
      return m_err.c_str();
    }
    catch( ... )
    {
      return "error building message for jsonrpc::exception";
    }
  }

private:
  int                 m_code{ 0 };
  std::string         m_message;
  std::string         m_data;
  mutable std::string m_err;
};

}  // namespace jsonrpc
