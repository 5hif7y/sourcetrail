# The presentation layer: the controllers and the view interfaces of the GUI
# (component/), the color scheme and the graph view style. It has no Qt; the Qt
# views in src/lib_gui implement its interfaces. The core (src/lib) does not
# depend on it: the Application reaches the front end through the ApplicationView
# interface, which PresentationApplicationView implements here (stage 3, doc 49).
#
# Headless programs (the CLI, the API, the indexer) do not link it, so it is only
# built when the GUI needs it.

add_library(Sourcetrail_presentation STATIC EXCLUDE_FROM_ALL
	ColorScheme.cpp
	ColorScheme.h
	PresentationApplicationView.cpp
	PresentationApplicationView.h
	component/Component.cpp
	component/Component.h
	component/ComponentFactory.cpp
	component/ComponentFactory.h
	component/ComponentManager.cpp
	component/ComponentManager.h
	component/NetworkFactory.cpp
	component/NetworkFactory.h
	component/Tab.cpp
	component/Tab.h
	component/controller/ActivationController.cpp
	component/controller/ActivationController.h
	component/controller/BookmarkController.cpp
	component/controller/BookmarkController.h
	component/controller/CodeController.cpp
	component/controller/CodeController.h
	component/controller/Controller.cpp
	component/controller/Controller.h
	component/controller/CustomTrailController.cpp
	component/controller/CustomTrailController.h
	component/controller/ErrorController.cpp
	component/controller/ErrorController.h
	component/controller/GraphController.cpp
	component/controller/GraphController.h
	component/controller/IDECommunicationController.cpp
	component/controller/IDECommunicationController.h
	component/controller/RefreshController.cpp
	component/controller/RefreshController.h
	component/controller/ScreenSearchController.cpp
	component/controller/ScreenSearchController.h
	component/controller/SearchController.cpp
	component/controller/SearchController.h
	component/controller/StatusBarController.cpp
	component/controller/StatusBarController.h
	component/controller/StatusController.cpp
	component/controller/StatusController.h
	component/controller/TabsController.cpp
	component/controller/TabsController.h
	component/controller/TooltipController.cpp
	component/controller/TooltipController.h
	component/controller/UndoRedoController.cpp
	component/controller/UndoRedoController.h
	component/controller/helper/ActivationListener.cpp
	component/controller/helper/ActivationListener.h
	component/controller/helper/BucketLayouter.cpp
	component/controller/helper/BucketLayouter.h
	component/controller/helper/ControllerProxy.h
	component/controller/helper/DummyEdge.h
	component/controller/helper/DummyNode.h
	component/controller/helper/ListLayouter.cpp
	component/controller/helper/ListLayouter.h
	component/controller/helper/NetworkProtocolHelper.cpp
	component/controller/helper/NetworkProtocolHelper.h
	component/controller/helper/ScreenSearchInterfaces.h
	component/controller/helper/SnippetMerger.cpp
	component/controller/helper/SnippetMerger.h
	component/controller/helper/TrailLayouter.cpp
	component/controller/helper/TrailLayouter.h
	component/view/BookmarkButtonsView.cpp
	component/view/BookmarkButtonsView.h
	component/view/BookmarkView.cpp
	component/view/BookmarkView.h
	component/view/CodeView.cpp
	component/view/CodeView.h
	component/view/CompositeView.cpp
	component/view/CompositeView.h
	component/view/CustomTrailView.h
	component/view/ErrorView.cpp
	component/view/ErrorView.h
	component/view/GraphView.cpp
	component/view/GraphView.h
	component/view/GraphViewStyle.cpp
	component/view/GraphViewStyle.h
	component/view/GraphViewStyleImpl.h
	component/view/MainView.cpp
	component/view/MainView.h
	component/view/RefreshView.cpp
	component/view/RefreshView.h
	component/view/ScreenSearchView.cpp
	component/view/ScreenSearchView.h
	component/view/SearchView.cpp
	component/view/SearchView.h
	component/view/StatusBarView.cpp
	component/view/StatusBarView.h
	component/view/StatusView.cpp
	component/view/StatusView.h
	component/view/TabbedView.cpp
	component/view/TabbedView.h
	component/view/TabsView.cpp
	component/view/TabsView.h
	component/view/TooltipView.cpp
	component/view/TooltipView.h
	component/view/UndoRedoView.cpp
	component/view/UndoRedoView.h
	component/view/View.cpp
	component/view/View.h
	component/view/ViewFactory.h
	component/view/ViewLayout.cpp
	component/view/ViewLayout.h
	component/view/ViewWidgetWrapper.cpp
	component/view/ViewWidgetWrapper.h
)

target_include_directories(Sourcetrail_presentation
	PUBLIC
		.
		component/view/helper
		component/view
		component/controller/helper
		component/controller
		component
)

target_link_libraries(Sourcetrail_presentation
	PUBLIC
		Sourcetrail_lib
)

setDefaultTargetOptions(Sourcetrail_presentation)

set_target_properties(Sourcetrail_presentation PROPERTIES
	UNITY_BUILD ON
	UNITY_BUILD_BATCH_SIZE 8
)
