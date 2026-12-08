add_executable(Sourcetrail WIN32
	main.cpp
	Sourcetrail.rc
)
setDefaultTargetOptions(Sourcetrail)

setAppOutputDirectory(Sourcetrail)

target_link_libraries(Sourcetrail
	PRIVATE
		Sourcetrail_lib
		Sourcetrail_lib_gui
		sourcetrail_api
		sourcetrail_builtin_plugins
)

if(BUILD_CXX_LANGUAGE_PACKAGE)
	target_link_libraries(Sourcetrail PRIVATE Sourcetrail_lib_cxx)
endif()

if(BUILD_JAVA_LANGUAGE_PACKAGE)
	target_link_libraries(Sourcetrail PRIVATE Sourcetrail_lib_java)
endif()

# Copy sourcetrail_api DLL to the executable directory so Windows can find it at runtime
if(WIN32 AND TARGET sourcetrail_api)
	add_custom_command(TARGET Sourcetrail POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
		$<TARGET_FILE:sourcetrail_api>
		$<TARGET_FILE_DIR:Sourcetrail>
	)
endif()

# Deploy the Qt platform plugin on Windows. The location comes from the imported
# Qt target, not from the vcpkg tree, so it works for every dependency source.
if(WIN32)
	if(SOURCETRAIL_DEPS STREQUAL "prebuilt" AND TARGET Qt6::windeployqt)
		# The official Qt is a set of DLLs: windeployqt copies them together with
		# the plugins they need (platforms, styles, imageformats, ...).
		add_custom_command(TARGET Sourcetrail POST_BUILD
			COMMAND Qt6::windeployqt
				--no-translations --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw
				$<IF:$<CONFIG:Debug>,--debug,--release>
				$<TARGET_FILE:Sourcetrail>
		)
	elseif(TARGET Qt6::QWindowsIntegrationPlugin)
		get_target_property(qwindowsPluginType Qt6::QWindowsIntegrationPlugin TYPE)
		# A static Qt links the plugin into the executable: nothing to copy.
		if(qwindowsPluginType MATCHES "^(MODULE|SHARED)_LIBRARY$")
			add_custom_command(TARGET Sourcetrail POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Sourcetrail>/platforms"
				COMMAND ${CMAKE_COMMAND} -E copy_if_different
					$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>
					"$<TARGET_FILE_DIR:Sourcetrail>/platforms"
			)
		endif()
	endif()
endif()

deploySourcetrailCore(Sourcetrail)
sourcetrailDeployRuntimeDlls(Sourcetrail)
