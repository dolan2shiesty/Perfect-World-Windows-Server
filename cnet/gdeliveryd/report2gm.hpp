
#ifndef __GNET_REPORT2GM_HPP
#define __GNET_REPORT2GM_HPP

#include "rpcdefs.h"
#include "callid.hxx"
#include "state.hxx"
#include "gdeliveryserver.hpp"
#include "report2gm_re.hpp"
namespace GNET
{

class Report2GM : public GNET::Protocol
{
	#include "report2gm"

	void Process(Manager *manager, Manager::Session::ID sid)
	{
		GDeliveryServer* dsm=GDeliveryServer::GetInstance();
		// the iweb GM tool is not used: the text reaches the online GMs' console
		// (Ctrl+G) through the whisper to "GM" the client sends with it (PrivateChat);
		// here the request is only logged and acknowledged
		Log::log(LOG_INFO, "Report2GM: roleid=%d pede ajuda ao GM (pos %.0f,%.0f,%.0f)", roleid, posx, posy, posz);
		dsm->Send(sid,Report2GM_Re(ERR_SUCCESS,roleid,localsid));
	}
};

};

#endif
