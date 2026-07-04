cmake_minimum_required(VERSION 3.16)

project(qhw_datastructures VERSION 0.1.0 LANGUAGES C)

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

option(QHW_DS_BUILD_TESTS "Build qhw-datastructures tests" ON)
option(QHW_DS_BUILD_BENCHMARKS "Build qhw-datastructures benchmarks" ON)

add_library(qhw_datastructures SHARED
	src/qhw_hash_table.c
	src/qhw_heap.c
	src/qhw_list.c
	src/qhw_rb_tree.c
	src/qhw_ring.c
)

target_compile_features(qhw_datastructures PUBLIC c_std_11)

target_include_directories(qhw_datastructures
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(qhw_datastructures PROPERTIES
	OUTPUT_NAME qhw_datastructures
	VERSION ${PROJECT_VERSION}
	SOVERSION 0
)

install(TARGETS qhw_datastructures
	EXPORT qhw_datastructuresTargets
	LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
	RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/
	DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

configure_package_config_file(
	cmake/qhw_datastructuresConfig.cmake.in
	${CMAKE_CURRENT_BINARY_DIR}/qhw_datastructuresConfig.cmake
	INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qhw_datastructures
)

write_basic_package_version_file(
	${CMAKE_CURRENT_BINARY_DIR}/qhw_datastructuresConfigVersion.cmake
	VERSION ${PROJECT_VERSION}
	COMPATIBILITY SameMajorVersion
)

install(EXPORT qhw_datastructuresTargets
	NAMESPACE qhw_datastructures::
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qhw_datastructures
)

install(FILES
	${CMAKE_CURRENT_BINARY_DIR}/qhw_datastructuresConfig.cmake
	${CMAKE_CURRENT_BINARY_DIR}/qhw_datastructuresConfigVersion.cmake
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qhw_datastructures
)

if(QHW_DS_BUILD_TESTS)
	enable_testing()

	add_executable(test_datastructures
		tests/c/test_datastructures.c
	)
	target_link_libraries(test_datastructures PRIVATE qhw_datastructures)

	add_test(NAME datastructures COMMAND test_datastructures)

	add_executable(test_datastructures_performance
		tests/c/test_datastructures_performance.c
	)
	target_link_libraries(test_datastructures_performance
		PRIVATE
			qhw_datastructures
	)

	add_test(
		NAME datastructures_performance
		COMMAND test_datastructures_performance
	)
	set_tests_properties(datastructures_performance
		PROPERTIES
			LABELS performance
	)
endif()

if(QHW_DS_BUILD_BENCHMARKS)
	add_executable(bench_datastructures
		benchmarks/bench_datastructures.c
	)
	target_link_libraries(bench_datastructures
		PRIVATE
			qhw_datastructures
	)
endif()
