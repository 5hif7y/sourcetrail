# The Java language plugin for Sourcetrail.
#
# Built as part of a Sourcetrail checkout (it is its submodule plugins/java): it
# links the core (Sourcetrail_lib).
#
# - sourcetrail_plugin_java (settings/): the settings of the Java source groups,
#   the detectors of the Java runtime, the JRE system libraries and Maven, and
#   the manifest "java-settings" (makeJavaSettingsPluginManifest) that registers
#   them. Built without the Java language package too, like the C/C++ one; then
#   it registers no factories and no prefillers. A shared library next to the
#   shared core.
# - Sourcetrail_lib_java (lib/): the JNI bridge of the indexer, the plugin
#   "java" loaded from app/plugins. Only with BUILD_JAVA_LANGUAGE_PACKAGE.
# - java_indexer/: the indexer itself, java-indexer.jar, built with Maven.
# - data/: deployed to <app>/data/java (the Gradle init script).

if(SOURCETRAIL_SHARED_CORE)
	set(sourcetrailJavaSettingsType SHARED)
else()
	set(sourcetrailJavaSettingsType STATIC)
endif()

add_library(sourcetrail_plugin_java ${sourcetrailJavaSettingsType}
	settings/JavaSettingsPlugin.cpp
	settings/JavaSettingsPlugin.h
	settings/SourceGroupSettingsJavaEmpty.h
	settings/SourceGroupSettingsJavaGradle.h
	settings/SourceGroupSettingsJavaMaven.h
	settings/SourceGroupSettingsWithClasspath.cpp
	settings/SourceGroupSettingsWithClasspath.h
	settings/SourceGroupSettingsWithJavaGradle.cpp
	settings/SourceGroupSettingsWithJavaGradle.h
	settings/SourceGroupSettingsWithJavaMaven.cpp
	settings/SourceGroupSettingsWithJavaMaven.h
	settings/SourceGroupSettingsWithJavaStandard.cpp
	settings/SourceGroupSettingsWithJavaStandard.h
	settings/SourceGroupSettingsWithSourceExtensionsJava.h
	settings/utilityJavaPathDetection.cpp
	settings/utilityJavaPathDetection.h
)
if(BUILD_JAVA_LANGUAGE_PACKAGE)
	target_sources(sourcetrail_plugin_java
		PRIVATE
			settings/path_detector/JavaPathDetector.cpp
			settings/path_detector/JavaPathDetector.h
			settings/path_detector/JavaPathDetectorLinuxWindowsMac.cpp
			settings/path_detector/JavaPathDetectorLinuxWindowsMac.h
			settings/path_detector/JreSystemLibraryPathDetector.cpp
			settings/path_detector/JreSystemLibraryPathDetector.h
			settings/path_detector/MavenPathDetectorUnixWindows.cpp
			settings/path_detector/MavenPathDetectorUnixWindows.h
	)
endif()

target_include_directories(sourcetrail_plugin_java
	PUBLIC
		settings
		settings/path_detector
)
target_link_libraries(sourcetrail_plugin_java PUBLIC Sourcetrail_lib)
setDefaultTargetOptions(sourcetrail_plugin_java)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_plugin_java PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(SOURCETRAIL_SHARED_CORE)
	set_target_properties(sourcetrail_plugin_java PROPERTIES
		OUTPUT_NAME "sourcetrail_java_settings"
		WINDOWS_EXPORT_ALL_SYMBOLS ON
	)
	# Next to the executables and the shared core, in <build>/<config>/app.
	setAppOutputDirectory(sourcetrail_plugin_java)
endif()

if(BUILD_JAVA_LANGUAGE_PACKAGE)
	# To set the `JAVA_HOME` environment variable automatically on Linux:
	# export JAVA_HOME=$(dirname $(dirname $(readlink -f $(which javac))))
	find_package(Java 21 REQUIRED)
	message(STATUS "Found Java ${Java_VERSION}: ${Java_JAVAC_EXECUTABLE}")

	find_package(JNI REQUIRED)
	message(STATUS "Found JNI ${JNI_VERSION}: ${JNI_INCLUDE_DIRS}")

	# Maven is needed to build the Java indexer JAR. If not found, only the JNI
	# bridge (lib/) is built.
	find_program(MVN_COMMAND NAMES "mvn")
	if (MVN_COMMAND)
		message(STATUS "Found Maven: ${MVN_COMMAND}")
		add_subdirectory(java_indexer)
	else()
		message(WARNING "Maven not found - java-indexer.jar will NOT be built. "
			"Install Maven and add it to PATH to enable the Java indexer. "
			"The JNI bridge plugin (sourcetrail_java_plugin) will still be compiled.")
	endif()

	add_subdirectory(lib)

	function(copyJavaData configDir)
		copyDirectory("${CMAKE_CURRENT_SOURCE_DIR}/data/" "${CMAKE_BINARY_DIR}/${configDir}/app/data/java/")
	endfunction()
	forEachBuildConfiguration(copyJavaData)
endif()
