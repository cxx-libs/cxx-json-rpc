#pragma once
#include "cxx/jsonrpc/json.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace jsonrpc
{

class error
{
public:
  error() = default;
  error( const std::int64_t code, const std::string_view message ) : m_code( code ), m_message( message ) {}
  error( const std::int64_t code, const std::string_view message, const json_arguments& data ) : m_code( code ), m_message( message ), m_data( data ) {}
  std::int64_t          code() const noexcept { return m_code; }
  std::string_view      message() const noexcept { return m_message; }
  const json_arguments& data() const noexcept { return m_data; }

private:
  std::int64_t   m_code{ 0 };
  std::string    m_message;
  json_arguments m_data;
};

}  // namespace jsonrpc
