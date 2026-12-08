#ifndef PRESENTATION_APPLICATION_VIEW_H
#define PRESENTATION_APPLICATION_VIEW_H

#include <memory>

#include "ApplicationView.h"

class IDECommunicationController;
class MainView;
class NetworkFactory;
class ViewFactory;

// The ApplicationView of the desktop app: the main view made by a ViewFactory,
// the graph and color styles, and the IDE communication made by a
// NetworkFactory (optional). Both factories must outlive this object.
class PresentationApplicationView: public ApplicationView
{
public:
	PresentationApplicationView(const ViewFactory* viewFactory, const NetworkFactory* networkFactory);
	~PresentationApplicationView() override;

	void initialize() override;
	void loadStyle(const FilePath& colorSchemePath) override;
	void setup(StorageAccess* storageAccess) override;

	void saveLayout() override;
	std::shared_ptr<DialogView> getDialogView(DialogView::UseCase useCase) override;

	void updateHistoryMenu(std::shared_ptr<MessageBase> message) override;
	void updateBookmarksMenu(const std::vector<std::shared_ptr<Bookmark>>& bookmarks) override;
	void updateRecentProjectMenu() override;

	void activateWindow() override;
	void loadWindow(bool showStartWindow) override;
	void hideStartScreen() override;
	void setTitle(const std::string& title) override;

	void clear() override;
	void refreshViews() override;
	void refreshUIState(bool isAfterIndexing) override;

private:
	const ViewFactory* m_viewFactory;
	const NetworkFactory* m_networkFactory;
	std::shared_ptr<MainView> m_mainView;
	std::shared_ptr<IDECommunicationController> m_ideCommunicationController;
};

#endif	  // PRESENTATION_APPLICATION_VIEW_H
