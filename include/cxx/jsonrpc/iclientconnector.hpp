#pragma once

#include "cxx/jsonrpc/error_code.hpp"
#include "cxx/jsonrpc/exception.hpp"
#include "cxx/jsonrpc/export.hpp"
#include "cxx/jsonrpc/id.hpp"
#include "cxx/jsonrpc/json.hpp"

#include <cstdint>
#include <future>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <variant>

namespace jsonrpc
{

class IClientConnector
{
public:
  template<class Rep = double, class Period = std::milli> void setTimeout( const std::chrono::duration<Rep, Period>& dur = std::chrono::milliseconds( 1000 ) ) { m_timeout = dur; }
  CXX_JSONRPC_API virtual ~IClientConnector() noexcept                                                                                           = default;
  CXX_JSONRPC_API virtual std::optional<std::string> SendRequest( const std::string_view request, const std::optional<id_t>& id = std::nullopt ) = 0;

protected:
  CXX_JSONRPC_API explicit IClientConnector() noexcept = default;
  std::chrono::duration<double, std::micro> m_timeout{ std::chrono::milliseconds( 1000 ) };
};

class ISyncClientConnector : public IClientConnector
{
public:
  CXX_JSONRPC_API explicit ISyncClientConnector() noexcept          = default;
  CXX_JSONRPC_API virtual ~ISyncClientConnector() noexcept override = default;
  CXX_JSONRPC_API std::optional<std::string> SendRequest( const std::string_view request, const std::optional<id_t>& id = std::nullopt ) final
  {
    auto fut = std::async( std::launch::async, [this, request]() { return SendAndReceive( request ); } );
    if( fut.wait_for( m_timeout ) == std::future_status::ready ) return fut.get();
    else
      return to_error( id, timeout, "timeout", std::chrono::duration<double, std::milli>( m_timeout ).count() );
  }

protected:
  CXX_JSONRPC_API virtual std::optional<std::string> SendAndReceive( const std::string_view request ) = 0;
};

class IAsyncClientConnector : public IClientConnector
{
public:
  explicit IAsyncClientConnector() noexcept          = default;
  virtual ~IAsyncClientConnector() noexcept override = default;

  CXX_JSONRPC_API std::optional<std::string> SendRequest( const std::string_view request, const std::optional<id_t>& id = std::nullopt ) final
  {
    nlohmann::json j = nlohmann::json::parse( request );
    if( !j.is_object() ) throw exception( invalid_request, "async connector only supports single requests" );
    if( !id.has_value() )
    {
      Send( request );
      return std::nullopt;
    }
    auto state = std::make_shared<promise_state>();
    auto fut   = state->promise.get_future().share();
    {
      std::lock_guard<std::mutex> lock( mtx_ );
      promises_[id.value()] = state;
    }

    Send( request );

    if( fut.wait_for( m_timeout ) == std::future_status::ready )
    {
      const std::optional<std::string> result = fut.get();
      {
        std::lock_guard<std::mutex> lock( mtx_ );
        promises_.erase( id.value() );
      }
      return result;
    }

    // timeout
    {
      std::lock_guard<std::mutex> lock( mtx_ );
      auto                        it = promises_.find( id.value() );
      if( it != promises_.end() )
      {
        it->second->expired = true;
        promises_.erase( it );
      }
    }
    return to_error( id, timeout, "timeout", std::chrono::duration<double, std::milli>( m_timeout ).count() );
  }

protected:
  CXX_JSONRPC_API virtual void Send( const std::string_view request ) = 0;

  CXX_JSONRPC_API void Receive( const std::string_view response )
  {
    try
    {
      nlohmann::json j = nlohmann::json::parse( response );

      if( !j.is_object() || !j.contains( "id" ) ) return;

      id_t id;

      if( j["id"].is_string() ) id = j["id"].get<std::string>();
      else if( j["id"].is_number_integer() )
        id = j["id"].get<std::int64_t>();
      else
        return;

      std::shared_ptr<promise_state> state;

      {
        std::lock_guard<std::mutex> lock( mtx_ );

        auto it = promises_.find( id );

        if( it == promises_.end() ) return;

        state = it->second;
      }

      if( state->expired.load() ) return;

      bool expected = false;

      if( !state->completed.compare_exchange_strong( expected, true ) ) return;

      try
      {
        state->promise.set_value( std::string( response ) );
      }
      catch( const std::future_error& )
      {
        // already satisfied/cancelled
      }
    }
    catch( const nlohmann::json::exception& )
    {
      // malformed transport payload
    }
  }

private:
  struct promise_state
  {
    std::promise<std::optional<std::string>> promise;
    std::atomic<bool>                        completed{ false };
    std::atomic<bool>                        expired{ false };
  };

  std::mutex mtx_;

  std::unordered_map<id_t, std::shared_ptr<promise_state>, id_hash> promises_;
};

}  // namespace jsonrpc
