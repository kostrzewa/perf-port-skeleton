add_benchmark(five_point_stencil.cpp)

target_include_directories(five_point_stencil PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_sources(five_point_stencil PRIVATE
  five_point_stencil/halo_exchange.cpp
  five_point_stencil/options.cpp
)
