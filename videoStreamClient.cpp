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

    for (;;) {
      std::array<std::uint8_t, 4> header;
      boost::asio::read(
          socket,
          boost::asio::buffer(header)); // throws if the server closes

      const std::uint32_t size =
          (header[0] << 24) | (header[1] << 16) | (header[2] << 8) | header[3];
      if (size == 0 || size > 16 * 1024 * 1024)
        break; // sanity check

      std::vector<std::uint8_t> jpg(size);
      boost::asio::read(socket, boost::asio::buffer(jpg));

      cv::Mat image = cv::imdecode(jpg, cv::IMREAD_COLOR);
      if (image.empty())
        continue;

      cv::imshow("seagull camera", image);
      if (cv::waitKey(1) == 27)
        break; // Esc to quit
    }
  } catch (const std::exception &e) {
    std::cerr << "disconnected: " << e.what() << "\n";
    return 0;
  }
}
