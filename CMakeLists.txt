CMAKE_MINIMUM_REQUIRED(VERSION 3.28.3)
project(window)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
FetchContent_Declare(
        threepp
        GIT_REPOSITORY https://github.com/markaren/threepp.git
        GIT_TAG 20b5d10         # use a tag/branch (required for GIT_SHALLOW)
        GIT_SHALLOW TRUE        # fetch only the tip to keep the download small
)
FetchContent_MakeAvailable(threepp)
find_package(unofficial-omniverse-physx-sdk CONFIG REQUIRED)
find_package(boost_asio CONFIG REQUIRED)
find_package(OpenCV REQUIRED)


add_executable(window)
add_executable(videoClient)
add_executable(server)

if(MSVC)
  target_compile_options(window PRIVATE /W4)
else()
  target_compile_options(window PRIVATE -Wall -Wextra)
endif()

if(MINGW)
  target_link_options(window PRIVATE -static -static-libgcc -static-libstdc++)
endif()
target_sources(window PRIVATE window.cpp)
target_link_libraries(window PRIVATE threepp::threepp unofficial::omniverse-physx-sdk::sdk Boost::asio ${OpenCV_LIBS})

target_sources(videoClient PRIVATE videoStreamClient.cpp)
target_link_libraries(videoClient PRIVATE Boost::asio ${OpenCV_LIBS})

target_sources(server PRIVATE networking/ServerEntry.cpp)
target_link_libraries(server PRIVATE Boost::asio)
