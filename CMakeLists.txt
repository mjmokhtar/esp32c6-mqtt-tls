cmake_minimum_required(VERSION 3.16)

# Versi firmware, dibaca lewat esp_app_get_description()->version
set(PROJECT_VER "0.1.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32c6-mqtt-tls)