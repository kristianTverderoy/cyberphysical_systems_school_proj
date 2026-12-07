
#include <atomic>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/streambuf.hpp>
#include <boost/asio/write.hpp>
#include <boost/system/detail/error_code.hpp>
#include <condition_variable>
#include <mutex>
#include <stop_token>
#include <thread>

namespace asio = boost::asio;
using asio::ip::tcp;
using boost::system::error_code;
using Frame = std::shared_ptr<const std::vector<std::uint8_t>>;

class Session : public std::enable_shared_from_this<Session> {
private:
  boost::asio::ip::tcp::socket socket;
  boost::asio::streambuf buffer;
  std::mutex mutex;
  std::condition_variable_any cv;
  Frame latestFrame;
  std::atomic<bool> isAlive{true};
  std::function<void(std::string)> onCommand;
  std::jthread writeThread;
  std::jthread readThread;

public:
  Session(boost::asio::ip::tcp::socket socket,
          std::function<void(std::string)> onCommand)
      : socket(std::move(socket)), onCommand(std::move(onCommand)),
        writeThread([this](std::stop_token token) { run(token); }),
        readThread([this](std::stop_token token) { readLoop(token); }) {}

  bool sessionAlive() const { return this->isAlive; }

  ~Session() {
    writeThread.request_stop();
    readThread.request_stop();

    cv.notify_all();

    boost::system::error_code ec;

    socket.shutdown(tcp::socket::shutdown_both, ec);
    socket.close(ec);
  }

  /**
   * Updates the latest frame
   */
  void push(Frame frame) {
    {
      std::lock_guard lock(mutex);
      latestFrame = std::move(frame);
    }
    cv.notify_one();
  }

private:
  /**
   * Blocks untill a new frame is available. It then sends the bytestream over
   * the socket.
   */
  void run(std::stop_token token) {
    while (true) {
      Frame frame;
      {
        std::unique_lock lock(mutex);
        if (!cv.wait(lock, token, [this] { return latestFrame != nullptr; })) {
          break;
        }
        frame = std::move(latestFrame);
        latestFrame = nullptr;
      }
      std::uint32_t n = frame->size();
      std::array<std::uint8_t, 4> header{std::uint8_t(n >> 24),
                                         std::uint8_t(n >> 16),
                                         std::uint8_t(n >> 8), std::uint8_t(n)};
      std::array<boost::asio::const_buffer, 2> buffers{
          boost::asio::buffer(header), boost::asio::buffer(*frame)};

      boost::system::error_code ec;
      boost::asio::write(socket, buffers, ec); // blocking
      if (ec)
        break; // client left
    }
    isAlive = false;
  }

  void readLoop(std::stop_token token) {
    boost::asio::streambuf buffer(1024);
    boost::system::error_code ec;

    while (!token.stop_requested()) {
      boost::asio::read_until(socket, buffer, '\n', ec);
      if (ec)
        break;

      std::istream stream(&buffer);
      std::string command;
      std::getline(stream, command);
      if (!command.empty() && command.back() == '\r') {
        command.pop_back();
      }
      if (!command.empty()) {
        onCommand(std::move(command));
      }
    }
    isAlive = false;
  }
};
