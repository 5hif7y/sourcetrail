#ifndef APPLICATION_VIEW_H
#define APPLICATION_VIEW_H

#include <memory>
#include <string>
#include <vector>

#include "DialogView.h"

class Bookmark;
class FilePath;
class MessageBase;
class StorageAccess;

// What the Application asks of a graphical front end. The core knows only this
// interface; the presentation library (src/lib_presentation) implements it with
// the main view, the views' style and the IDE communication. A headless program
// (the CLI, the API, the tests) passes none.
class ApplicationView
{
public:
	virtual ~ApplicationView();

	// Before the settings load: prepares what loadStyle needs.
	virtual void initialize() = 0;
	// Applies a color scheme to the views.
	virtual void loadStyle(const FilePath& colorSchemePath) = 0;
	// Creates the main view and starts listening to the IDE.
	virtual void setup(StorageAccess* storageAccess) = 0;

	virtual void saveLayout() = 0;
	virtual std::shared_ptr<DialogView> getDialogView(DialogView::UseCase useCase) = 0;

	virtual void updateHistoryMenu(std::shared_ptr<MessageBase> message) = 0;
	virtual void updateBookmarksMenu(const std::vector<std::shared_ptr<Bookmark>>& bookmarks) = 0;
	virtual void updateRecentProjectMenu() = 0;

	virtual void activateWindow() = 0;
	virtual void loadWindow(bool showStartWindow) = 0;
	virtual void hideStartScreen() = 0;
	virtual void setTitle(const std::string& title) = 0;

	virtual void clear() = 0;
	virtual void refreshViews() = 0;
	virtual void refreshUIState(bool isAfterIndexing) = 0;
};

#endif	  // APPLICATION_VIEW_H
