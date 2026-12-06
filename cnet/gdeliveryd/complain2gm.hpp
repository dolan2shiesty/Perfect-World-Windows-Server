
#ifndef __GNET_COMPLAIN2GM_HPP
#define __GNET_COMPLAIN2GM_HPP

#include "rpcdefs.h"
#include "callid.hxx"
#include "state.hxx"
#include "gdeliveryserver.hpp"
#include "complain2gm_re.hpp"
namespace GNET
{

class Complain2GM : public GNET::Protocol
{
	#include "complain2gm"

	void Process(Manager *manager, Manager::Session::ID sid)
	{
		GDeliveryServer* dsm=GDeliveryServer::GetInstance();
		this->zoneid=dsm->zoneid;
		// no iweb GM tool here; see report2gm.hpp
		if (dsm->iweb_sid != _SID_INVALID)
			dsm->Send(dsm->iweb_sid, this);
		Log::log(LOG_INFO, "Complain2GM: roleid=%d denuncia ao GM (pos %.0f,%.0f,%.0f)", roleid, posx, posy, posz);
		dsm->Send(sid,Complain2GM_Re(ERR_SUCCESS,roleid,localsid));
	}
};

};

#endif
