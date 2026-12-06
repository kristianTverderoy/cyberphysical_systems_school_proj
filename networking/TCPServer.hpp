
#include "Session.hpp"
#include <boost/asio.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/system/detail/error_code.hpp>
#include <mutex>
#include <thread>
class TCPServer {
private:
  bool isRunning = false;
  std::mutex mutex;
  boost::asio::io_context ioContext;
  boost::asio::ip::tcp::acceptor acceptor;
  std::vector<std::unique_ptr<Session>> sessions;
  std::jthread thread;

public:
  explicit TCPServer(unsigned short port)
      : acceptor(ioContext, boost::asio::ip::tcp::endpoint(
                                boost::asio::ip::tcp::v4(), port)),
        thread([this] { acceptClients(); }) {}

  ~TCPServer() { acceptor.close(); }

  /**
   * Sends data to all connected clients.
   */
  void broadcast(std::vector<std::uint8_t> data) {
    auto frame =
        std::make_shared<const std::vector<std::uint8_t>>(std::move(data));
    std::lock_guard lock(mutex);
    // remove sessions no longer active, before sending data to them.
    std::erase_if(sessions, [](auto &s) { return !s->sessionAlive(); });
    for (auto &session : sessions) {
      session->push(frame);
    }
  }

private:
  /**
   * Runs a loop on a thread to accept incomming connections, and add them to
   * the list of sessions.
   */
  void acceptClients() {
    while (true) {
      boost::system::error_code ec;
      boost::asio::ip::tcp::socket socket = acceptor.accept(ec);
      if (ec) {
        break;
      }
      std::lock_guard lock(mutex);
      sessions.push_back(std::make_unique<Session>(std::move(socket)));
    }
  }
};
