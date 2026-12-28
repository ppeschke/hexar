#include "MessageQueue.h"
using namespace std;

namespace client
{

const size_t LOG_LENGTH = 20;	//more than fits on screen
const float NOTICE_SECONDS = 4.0f;

void MessageQueue::Run(float seconds)
{
	noticeSeconds -= seconds;
	if(noticeSeconds <= 0.0f)
		notice.clear();
}

void MessageQueue::AddMessage(const string& msg)
{
	log.push_back(msg);
	if(log.size() > LOG_LENGTH)
		log.pop_front();
}

void MessageQueue::SetNotice(const string& msg)
{
	notice = msg;
	noticeSeconds = NOTICE_SECONDS;
}
}
