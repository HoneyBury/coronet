// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/types.hpp"
#include "coronet/net/inet_address.hpp"

namespace coronet::event { class EventLoop; class EventLoopThreadPool; }

namespace coronet::tcp {

class Acceptor;

/// High-level TCP server. Owns one Acceptor on the base EventLoop and
/// (future work) a pool of worker EventLoops for connection dispatch.
class TcpServer : public base::Noncopyable {
public:
    enum class Option { NoReusePort, ReusePort };

    using ThreadInitCallback = std::function<void(event::EventLoop*)>;

    TcpServer(event::EventLoop* loop,
              const net::InetAddress& listen_addr,
              std::string name,
              Option opt = Option::NoReusePort);
    ~TcpServer();

    void start();

    [[nodiscard]] const std::string&      name()        const noexcept { return name_; }
    [[nodiscard]] const net::InetAddress& listen_addr() const noexcept { return listen_; }
    [[nodiscard]] event::EventLoop*       loop()        const noexcept { return loop_; }

    /// Number of I/O worker threads.
    ///   * 0 — all connections handled by the acceptor's base loop
    ///   * n — accept on base loop, connections dispatched round-robin to
    ///         `n` dedicated I/O loops.
    /// Must be called BEFORE start().
    void set_thread_num(std::size_t num);

    /// Optional hook invoked on each worker loop thread before it runs.
    void set_thread_init_callback(ThreadInitCallback cb) {
        thread_init_cb_ = std::move(cb);
    }

    void set_connection_callback(ConnectionCallback cb)       { connection_cb_ = std::move(cb); }
    void set_message_callback(MessageCallback cb)             { message_cb_    = std::move(cb); }
    void set_write_complete_callback(WriteCompleteCallback cb){ write_cb_      = std::move(cb); }

    /// All I/O loops (including the acceptor's loop when thread_num==0).
    [[nodiscard]] std::vector<event::EventLoop*> io_loops() const;

private:
    using ConnectionMap = std::map<std::string, TcpConnectionPtr>;

    void new_connection(int sockfd, const net::InetAddress& peer);
    void remove_connection(const TcpConnectionPtr& conn);
    void remove_connection_in_loop(const TcpConnectionPtr& conn);

    event::EventLoop*                              loop_;
    net::InetAddress                               listen_;
    std::string                                    name_;
    std::unique_ptr<Acceptor>                      acceptor_;
    std::unique_ptr<event::EventLoopThreadPool>    thread_pool_;
    ThreadInitCallback                             thread_init_cb_;
    ConnectionCallback                             connection_cb_;
    MessageCallback                                message_cb_;
    WriteCompleteCallback                          write_cb_;
    std::atomic<bool>                              started_{false};
    int                                            next_conn_id_{1};
    ConnectionMap                                  connections_;
};

}  // namespace coronet::tcp
