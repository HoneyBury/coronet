// SPDX-License-Identifier: MIT
#pragma once

#include <any>
#include <atomic>
#include <memory>
#include <string>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/types.hpp"
#include "coronet/net/buffer.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/net/socket.hpp"

namespace coronet::event { class Channel; class EventLoop; }

namespace coronet::tcp {

/// Represents one established TCP connection. Not opened or closed by
/// user code directly; created by TcpServer/TcpClient via shared_ptr.
class TcpConnection : public base::Noncopyable,
                      public std::enable_shared_from_this<TcpConnection> {
public:
    TcpConnection(event::EventLoop* loop, std::string name, int sockfd,
                  const net::InetAddress& local, const net::InetAddress& peer);
    ~TcpConnection();

    [[nodiscard]] event::EventLoop*        loop()       const noexcept { return loop_; }
    [[nodiscard]] const std::string&        name()       const noexcept { return name_; }
    [[nodiscard]] const net::InetAddress&   local_addr() const noexcept { return local_; }
    [[nodiscard]] const net::InetAddress&   peer_addr()  const noexcept { return peer_;  }
    [[nodiscard]] bool                      connected()  const noexcept { return state_ == State::Connected; }
    [[nodiscard]] bool                      disconnected() const noexcept { return state_ == State::Disconnected; }

    void send(std::string_view msg);
    void send(net::Buffer* buf);
    void shutdown();        // half-close
    void force_close();
    void set_tcp_no_delay(bool on);

    void set_connection_callback     (ConnectionCallback cb)     { connection_cb_    = std::move(cb); }
    void set_message_callback        (MessageCallback cb)        { message_cb_       = std::move(cb); }
    void set_write_complete_callback (WriteCompleteCallback cb)  { write_cb_         = std::move(cb); }
    void set_close_callback          (CloseCallback cb)          { close_cb_         = std::move(cb); }
    void set_high_water_mark_callback(HighWaterMarkCallback cb, usize hw) {
        high_water_cb_ = std::move(cb);
        high_water_    = hw;
    }

    net::Buffer* input_buffer()  noexcept { return &input_; }
    net::Buffer* output_buffer() noexcept { return &output_; }

    // Lifecycle hooks driven by TcpServer/TcpClient ----------------------
    void connect_established();
    void connect_destroyed();

    void set_context(std::any ctx) { context_ = std::move(ctx); }
    [[nodiscard]] const std::any& context() const noexcept { return context_; }

private:
    enum class State : std::uint8_t { Disconnected, Connecting, Connected, Disconnecting };

    void handle_read(Timestamp recv_time);
    void handle_write();
    void handle_close();
    void handle_error();

    void send_in_loop(const void* data, usize len);
    void shutdown_in_loop();
    void force_close_in_loop();

    event::EventLoop*                loop_;
    std::string                      name_;
    std::atomic<State>               state_{State::Connecting};
    net::Socket                      socket_;
    std::unique_ptr<event::Channel>  channel_;
    net::InetAddress                 local_;
    net::InetAddress                 peer_;

    net::Buffer                      input_;
    net::Buffer                      output_;

    ConnectionCallback      connection_cb_;
    MessageCallback         message_cb_;
    WriteCompleteCallback   write_cb_;
    HighWaterMarkCallback   high_water_cb_;
    CloseCallback           close_cb_;
    usize                   high_water_{64 * 1024 * 1024};
    std::any                context_;
};

}  // namespace coronet::tcp
