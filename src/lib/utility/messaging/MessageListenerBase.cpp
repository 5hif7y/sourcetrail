#include "MessageListenerBase.h"
#include "MessageQueue.h"

MessageListenerBase::MessageListenerBase()
{
	MessageQueue::getInstance()->registerListener(this);
	m_registered = true;
}

MessageListenerBase::~MessageListenerBase()
{
	unregister();
}

void MessageListenerBase::unregister()
{
	if (m_registered)
	{
		MessageQueue::getInstance()->unregisterListener(this);
		m_registered = false;
	}
}

std::string MessageListenerBase::getType() const
{
	return "MessageListenerBase";
}

void MessageListenerBase::handleMessageBase(MessageBase * /* message */)
{
}

TabId MessageListenerBase::getSchedulerId() const
{
	return TabId::NONE;
}
