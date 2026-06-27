cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smartcharge_neo)

target_sources(app PRIVATE
  src/main.c
  src/drivers/relay_driver.c
  src/drivers/button_driver.c
  src/drivers/led_driver.c
  src/drivers/current_sensor.c
  src/drivers/solar_driver.c
  src/managers/power_manager.c
  src/managers/interface_manager.c
  src/managers/solar_manager.c
  src/services/ble_service.c
)

target_include_directories(app PRIVATE src)
