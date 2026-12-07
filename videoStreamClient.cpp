#include <boost/asio.hpp>
#include <cstdint>
#include <iostream>
#include <opencv2/opencv.hpp>
#include <vector>
using boost::asio::ip::tcp;

int main() {
  try {
    boost::asio::io_context ctx;
    tcp::socket socket(ctx);

    boost::asio::connect(socket,
                         tcp::resolver(ctx).resolve("127.0.0.1", "5000"));

    // Sends newline-terminated commands to the server.
    auto sendCommand = [&](const std::string &command) {
      const std::string message = command + "\n";
      boost::asio::write(socket, boost::asio::buffer(message));
    };

    for (;;) {
      std::array<std::uint8_t, 4> header{};

      boost::asio::read(socket, boost::asio::buffer(header));

      // Decode the 4-byte big-endian frame size.
      const std::uint32_t size = (static_cast<std::uint32_t>(header[0]) << 24) |
                                 (static_cast<std::uint32_t>(header[1]) << 16) |
                                 (static_cast<std::uint32_t>(header[2]) << 8) |
                                 static_cast<std::uint32_t>(header[3]);

      if (size == 0 || size > 16 * 1024 * 1024) {
        break;
      }

      std::vector<std::uint8_t> jpg(size);

      boost::asio::read(socket, boost::asio::buffer(jpg));

      cv::Mat image = cv::imdecode(jpg, cv::IMREAD_COLOR);

      if (image.empty()) {
        continue;
      }

      cv::imshow("seagull camera", image);

      const int key = cv::waitKey(1);

      if (key == 27) {
        break;
      }

      if (key == 'r' || key == 'R') {
        sendCommand("RESET");
      } else if (key == 'h' || key == 'H') {
        sendCommand("HUNT");
      }
    }
  } catch (const std::exception &e) {
    std::cerr << "Disconnected: " << e.what() << "\n";
    return 0;
  }

  return 0;
}
