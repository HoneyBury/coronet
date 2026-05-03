// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/types.hpp"
#include "coronet/net/inet_address.hpp"

namespace coronet::event { class EventLoop; }

namespace coronet::tcp {

class Connector;

/// TCP client with auto-reconnect capability.
class TcpClient : public base::Noncopyable {
public:
    TcpClient(event::EventLoop* loop,
              const net::InetAddress& server_addr,
              std::string name);
    ~TcpClient();

    void connect();
    void disconnect();
    void stop();

    [[nodiscard]] TcpConnectionPtr  connection() const;
    [[nodiscard]] event::EventLoop* loop()       const noexcept { return loop_; }
    [[nodiscard]] bool              retry()      const noexcept { return retry_; }
    void                            enable_retry(bool on) noexcept { retry_ = on; }
    [[nodiscard]] const std::string& name()      const noexcept { return name_; }

    void set_connection_callback(ConnectionCallback cb)       { connection_cb_ = std::move(cb); }
    void set_message_callback(MessageCallback cb)             { message_cb_    = std::move(cb); }
    void set_write_complete_callback(WriteCompleteCallback cb){ write_cb_      = std::move(cb); }

private:
    void new_connection(int sockfd);
    void remove_connection(const TcpConnectionPtr& conn);

    event::EventLoop*           loop_;
    std::shared_ptr<Connector>  connector_;
    std::string                 name_;
    ConnectionCallback          connection_cb_;
    MessageCallback             message_cb_;
    WriteCompleteCallback       write_cb_;
    std::atomic<bool>           retry_{false};
    std::atomic<bool>           connect_{true};
    int                         next_conn_id_{1};
    mutable std::mutex          mutex_;
    TcpConnectionPtr            connection_;
};

}  // namespace coronet::tcp
