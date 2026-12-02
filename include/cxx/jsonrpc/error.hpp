#pragma once
#include "cxx/jsonrpc/id.hpp"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

namespace jsonrpc
{

class error
{
public:
  error() = default;
  error( const std::int64_t code, const std::string_view message ) : m_code( code ), m_message( message ) {}
  error( const std::int64_t code, const std::string_view message, const nlohmann::json& data ) : m_code( code ), m_message( message ), m_data( data ) {}
  std::int64_t          code() const noexcept { return m_code; }
  std::string_view      message() const noexcept { return m_message; }
  const nlohmann::json& data() const noexcept { return m_data; }

private:
  std::int64_t   m_code{ 0 };
  std::string    m_message;
  nlohmann::json m_data;
};

}  // namespace jsonrpc
