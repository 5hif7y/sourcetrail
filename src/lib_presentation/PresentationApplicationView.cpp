#include "PresentationApplicationView.h"

#include "ColorScheme.h"
#include "GraphViewStyle.h"
#include "IDECommunicationController.h"
#include "MainView.h"
#include "NetworkFactory.h"
#include "ViewFactory.h"

PresentationApplicationView::PresentationApplicationView(
	const ViewFactory* viewFactory, const NetworkFactory* networkFactory)
	: m_viewFactory(viewFactory), m_networkFactory(networkFactory)
{
}

PresentationApplicationView::~PresentationApplicationView() = default;

void PresentationApplicationView::initialize()
{
	GraphViewStyle::setImpl(m_viewFactory->createGraphStyleImpl());
}

void PresentationApplicationView::loadStyle(const FilePath& colorSchemePath)
{
	ColorScheme::getInstance()->load(colorSchemePath);
	GraphViewStyle::loadStyleSettings();
}

void PresentationApplicationView::setup(StorageAccess* storageAccess)
{
	m_mainView = m_viewFactory->createMainView(storageAccess);
	m_mainView->setup();

	if (m_networkFactory != nullptr)
	{
		m_ideCommunicationController = m_networkFactory->createIDECommunicationController(
			storageAccess);
		m_ideCommunicationController->startListening();
	}
}

void PresentationApplicationView::saveLayout()
{
	m_mainView->saveLayout();
}

std::shared_ptr<DialogView> PresentationApplicationView::getDialogView(DialogView::UseCase useCase)
{
	return m_mainView->getDialogView(useCase);
}

void PresentationApplicationView::updateHistoryMenu(std::shared_ptr<MessageBase> message)
{
	m_mainView->updateHistoryMenu(message);
}

void PresentationApplicationView::updateBookmarksMenu(
	const std::vector<std::shared_ptr<Bookmark>>& bookmarks)
{
	m_mainView->updateBookmarksMenu(bookmarks);
}

void PresentationApplicationView::updateRecentProjectMenu()
{
	m_mainView->updateRecentProjectMenu();
}

void PresentationApplicationView::activateWindow()
{
	m_mainView->activateWindow();
}

void PresentationApplicationView::loadWindow(bool showStartWindow)
{
	m_mainView->loadWindow(showStartWindow);
}

void PresentationApplicationView::hideStartScreen()
{
	m_mainView->hideStartScreen();
}

void PresentationApplicationView::setTitle(const std::string& title)
{
	m_mainView->setTitle(title);
}

void PresentationApplicationView::clear()
{
	m_mainView->clear();
}

void PresentationApplicationView::refreshViews()
{
	m_mainView->refreshViews();
}

void PresentationApplicationView::refreshUIState(bool isAfterIndexing)
{
	m_mainView->refreshUIState(isAfterIndexing);
}
