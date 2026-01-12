add_executable(producer examples/producer.cpp)
target_link_libraries(producer PRIVATE ipc)

add_executable(consumer examples/consumer.cpp)
target_link_libraries(consumer PRIVATE ipc)
