cmake_minimum_required(VERSION 3.13)
project({{cookiecutter.module_name}} C)

set(CMAKE_C_STANDARD 11)
{% if cookiecutter.kind == 'crf' %}
set(CRF_DIR "" CACHE PATH "The CRF library: languages/c/c_rf of chsm")
if(NOT EXISTS "${CRF_DIR}/inc/crf.h")
    message(FATAL_ERROR "Say where the CRF library is: cmake -B build -DCRF_DIR=<chsm>/languages/c/c_rf")
endif()
add_library(crf STATIC ${CRF_DIR}/src/chsm.c ${CRF_DIR}/src/cpool.c ${CRF_DIR}/src/cqueue.c ${CRF_DIR}/src/crf.c)
target_include_directories(crf PUBLIC ${CRF_DIR}/inc)
{% endif %}

add_library({{cookiecutter.module_name}} STATIC src/{{cookiecutter.module_name}}.c src/{{cookiecutter.module_name}}_functions.c)
target_include_directories({{cookiecutter.module_name}} PUBLIC inc)
{% if cookiecutter.kind == 'crf' %}
target_link_libraries({{cookiecutter.module_name}} PUBLIC crf)
{% endif %}

enable_testing()
add_executable({{cookiecutter.module_name}}_test test/main.c)
target_link_libraries({{cookiecutter.module_name}}_test PRIVATE {{cookiecutter.module_name}})
add_test(NAME {{cookiecutter.module_name}} COMMAND {{cookiecutter.module_name}}_test)
