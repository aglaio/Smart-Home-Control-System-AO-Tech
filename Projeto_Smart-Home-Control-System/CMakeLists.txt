# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

if(DEFINED ENV{RMAKER_PATH})
  set(RMAKER_PATH $ENV{RMAKER_PATH})
else()
  set(RMAKER_PATH ${CMAKE_CURRENT_LIST_DIR}/../..)
endif(DEFINED ENV{RMAKER_PATH})

# Inclui o ssd1306 e apenas os componentes necessários do esp-idf-lib-master (sem o button conflitante)
set(EXTRA_COMPONENT_DIRS
    "C:/Users/aglai/esp/esp-idf-ssd1306/components/ssd1306"
    "C:/Users/aglai/esp/esp-idf-lib-master/components/dht"
    "C:/Users/aglai/esp/esp-idf-lib-master/components/esp_idf_lib_helpers"
)

set(PROJECT_VER "1.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(Projeto_Smart-Home-Control-System_v01)
