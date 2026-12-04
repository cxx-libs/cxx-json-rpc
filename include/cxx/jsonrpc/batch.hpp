#pragma once
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"
#include "cxx/jsonrpc/json.hpp"

#include <string_view>
#include <vector>

namespace jsonrpc
{

class BatchRequest
{
public:
  CXX_JSONRPC_API BatchRequest() : m_id( "batch_id" + std::to_string( ++m_index ) ) {}

  CXX_JSONRPC_API BatchRequest& AddMethodCall( const id_t& id, const std::string_view name, const positional_parameter& params = {} )
  {
    m_batch.push_back( to_request( id, name, params ) );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNamedMethodCall( const id_t& id, const std::string_view name, const named_parameter& params = {} )
  {
    m_batch.push_back( to_request( id, name, params ) );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNotificationCall( const std::string_view name, const positional_parameter& params = {} )
  {
    m_batch.push_back( to_request( std::nullopt, name, params ) );
    return *this;
  }

  CXX_JSONRPC_API BatchRequest& AddNamedNotificationCall( const std::string_view name, const named_parameter& params = {} )
  {
    m_batch.push_back( to_request( std::nullopt, name, params ) );
    return *this;
  }

  CXX_JSONRPC_API const std::string operator()() const
  {
    std::string ret{ '[' };
    for( const auto& request: m_batch )
    {
      if( ret.size() > 1 ) ret += ',';
      ret += request;
    }
    return ret + "]";
  }

  const id_t& id() const noexcept { return m_id; }

private:
  inline static std::size_t m_index{ 0 };
  id_t                      m_id;
  std::vector<std::string>  m_batch;
};

}  // namespace jsonrpc
