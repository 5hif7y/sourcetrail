# Qt / External_lib_qt
#
# vcpkg/system: Qt from the vcpkg tree or the system.
# prebuilt:     Qt from the official installers, fetched with aqtinstall
#               (CMAKE_PREFIX_PATH comes from .deps/deps.cmake).

if (NOT BUILD_GUI)
	return()
endif()

set(QT_NO_PRIVATE_MODULE_WARNING ON)

set(QT_MIN_VERSION 6.8.3)
# set (QT_MAX_VERSION_HEX 0x060802)

find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED
	COMPONENTS
		Widgets
		Network
		Svg
)
message(STATUS "Found Qt ${Qt6_VERSION}: ${Qt6Core_INCLUDE_DIRS}")

add_library(External_lib_qt INTERFACE)

# Enable warnings for deprecated APIs:
target_compile_definitions(External_lib_qt
	INTERFACE
		# QT_DISABLE_DEPRECATED_UP_TO=${QT_MAX_VERSION_HEX}
		# QT_ENABLE_STRICT_MODE_UP_TO=${QT_MAX_VERSION_HEX}
		QT_NO_FOREACH
		# Only the Q_SIGNALS/Q_SLOTS/Q_EMIT macros, not the bare keywords, which clash
		# with other libraries (TBB, newer Clang headers):
		QT_NO_KEYWORDS
		QT_NO_NARROWING_CONVERSIONS_IN_CONNECT
		QT_NO_QASCONST
		QT_USE_NODISCARD_FILE_OPEN
		QT_NO_QSNPRINTF

		# Prevent creating QPixmap inadvertently with 'const char []':
		QT_NO_IMAGEFORMAT_XPM
)

target_link_libraries(External_lib_qt
	INTERFACE
		Qt6::Widgets
		Qt6::Network
		Qt6::Svg
)
