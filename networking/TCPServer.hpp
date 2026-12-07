
#include "CommandQueue.hpp"
#include "Session.hpp"
#include <boost/asio.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/address_v4.hpp>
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
  CommandQueue commands;
  std::vector<std::unique_ptr<Session>> sessions;
  std::jthread thread;

public:
  explicit TCPServer(unsigned short port)
      : acceptor(ioContext, boost::asio::ip::tcp::endpoint(
                                boost::asio::ip::tcp::v4(), port)),
        thread([this] { acceptClients(); }) {}

  ~TCPServer() {
    thread.request_stop();

    // server is locked in blocking state when accepting, so we need to wake it
    // with a "fake" connection before we can destroy it.
    boost::system::error_code ec;
    boost::asio::io_context wakeUpContext;
    boost::asio::ip::tcp::socket wake(wakeUpContext);
    wake.connect(
        boost::asio::ip::tcp::endpoint(boost::asio::ip::address_v4::loopback(),
                                       acceptor.local_endpoint().port()),
        ec);

    acceptor.close(ec);
  }

  bool pollCommand(std::string &out) { return commands.pop(out); }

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
      sessions.push_back(std::make_unique<Session>(
          std::move(socket),
          [this](std::string command) { commands.push(std::move(command)); }));
    }
  }
};
