#ifndef __TIMER_MANAGER_H
#define __TIMER_MANAGER_H

#include "map.h"

#include "conf.h"
#include "itimer.h"
#include "thread.h"
#include "binder.h"
#include "maperaser.h"
#include <vector>
#include <string>
#include <stdlib.h>
#include <stdio.h>

namespace GNET
{

	class TimerManager : public Protocol::Manager
	{
		typedef	gnet_map<Session::ID, AbstractBinder*>	BinderMap;
		BinderMap		bindermap;
		Thread::Mutex	locker;

		bool	compress;
		size_t	size_threshold;
		int		flush_count;

		bool SizePolicy(size_t size) { return 0 == size_threshold || size<size_threshold; }
		void FlushBuffer()
		{
			Thread::Mutex::Scoped l(locker);
			if( ++ flush_count == 1000 )
			{
				flush_count = 0;
				MapEraser<BinderMap> e(bindermap);
				for( BinderMap::iterator it = bindermap.begin(), ie = bindermap.end(); it != ie; ++it )
				{
					if( (*it).second->size() > 0 && Send( (*it).first, (*it).second) )
					{
						(*it).second->clear();
					}
					else
					{
						(*it).second->Destroy();
						e.push(it);
					}
				}
			}
			else
			{
				MapEraser<BinderMap> e(bindermap);
				for( BinderMap::iterator it = bindermap.begin(), ie = bindermap.end(); it != ie; ++it )
				{
					if( (*it).second->size() > 0 )
					{
						if( Send( (*it).first, (*it).second) )
						{
							(*it).second->clear();
						}
						else
						{
							(*it).second->Destroy();
							e.push(it);
						}
					}
				}
			}
		}

		// dynamic sender interval: "players:usec, players:usec, ..." - from N
		// players on, flush every usec. Goes down only 10% below a step's
		// threshold, so it does not flip around a limit.
		struct SenderStep { size_t players; size_t ticks; size_t usec; };
		std::vector<SenderStep> sender_steps;
		size_t sender_step;
		size_t NextSenderTicks()
		{
			size_t n = SenderLoad();
			size_t c = sender_step;
			while (c + 1 < sender_steps.size() && n >= sender_steps[c + 1].players) ++c;
			while (c > 0 && n * 10 < sender_steps[c].players * 9) --c;
			if (c != sender_step)
			{
				sender_step = c;
				fprintf(stderr, "info : glinkd: %u jogadores, intervalo de envio %u ms\n", (unsigned)n, (unsigned)(sender_steps[c].usec / 1000));
				fflush(stderr);
			}
			return sender_steps[c].ticks;
		}
		class Timer : public IntervalTimer::Observer
		{
		public:
			TimerManager * manager;

			Timer(TimerManager * m) : manager(m) { }

			bool Update( )
			{
				manager->FlushBuffer();
				if (!manager->sender_steps.empty())
					SetInterval(manager->NextSenderTicks());
				return true;
			}
		};
		TimerManager::Timer	timer;
	public:
		explicit TimerManager() : locker("TimerManager::locker"), compress(false), size_threshold(0), flush_count(0), sender_step(0), timer(this)
		{
		}

		~TimerManager()
		{
			FlushBuffer();
		} 

		void SetCompress( bool b ) { compress = b; }

		void SetTimerSenderSize(size_t size_limit) { size_threshold = size_limit >=0 ? size_limit : 0; }

		void RunTimerSender( size_t ticks=1 )
		{
			if (!sender_steps.empty()) ticks = sender_steps[0].ticks;
			IntervalTimer::Attach( &timer, ticks );
		}
		// players used to pick the sender interval (glinkd: roles in game)
		virtual size_t SenderLoad() { return bindermap.size(); }
		// "0:20000, 200:35000, ..." (players:microseconds); empty = fixed interval.
		// Returns false if the text is not valid (the fixed interval is kept).
		bool SetSenderSteps(const std::string &spec)
		{
			std::vector<SenderStep> v;
			const char *p = spec.c_str();
			size_t res = IntervalTimer::Resolution() > 0 ? IntervalTimer::Resolution() : 1;
			while (*p)
			{
				while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';') ++p;
				if (!*p) break;
				char *e;
				long players = strtol(p, &e, 10);
				if (e == p || *e != ':' || players < 0) return false;
				p = e + 1;
				long usec = strtol(p, &e, 10);
				if (e == p || usec <= 0) return false;
				p = e;
				SenderStep s;
				s.players = (size_t)players;
				s.usec = (size_t)usec;
				s.ticks = s.usec / res > 0 ? s.usec / res : 1;
				if (!v.empty() && s.players <= v.back().players) return false;
				v.push_back(s);
			}
			if (v.empty()) return false;
			sender_steps = v;
			sender_step = 0;
			return true;
		}
		template<typename _Iterator, typename _Function>
		void AccumulateSend( _Iterator __first, _Iterator __last, const Protocol* p, _Function __f)
		{
			Octets oct = p->Encode();
			Thread::Mutex::Scoped l(locker);
			for (_Iterator _it=__first; _it!=__last; ++_it )
			{
				Protocol::Manager::Session::ID sid = __f(*_it);
				BinderMap::iterator it = bindermap.find(sid);
				if( bindermap.end() == it )
					it = bindermap.insert(std::make_pair(sid, 
							(AbstractBinder*) Protocol::Create( compress ? PROTOCOL_COMPRESSBINDER : PROTOCOL_BINDER ))).first;
				if (!SizePolicy((*it).second->size()+oct.size()+64))
				{
					Send( (*it).first, (*it).second);
					(*it).second->clear();
				}
				(*it).second->bind(oct);
			}
		}
		template<typename _Iterator, typename _Function>
		void AccumulateSend( _Iterator __first, _Iterator __last, const Protocol& p, _Function __f)
		{
			return AccumulateSend(__first,__last,&p,__f);
		}
		bool AccumulateSend( Protocol::Manager::Session::ID sid,const Protocol* p )
		{
			Octets oct = p->Encode();

			Thread::Mutex::Scoped l(locker);
			BinderMap::iterator it = bindermap.find(sid);

			if( bindermap.end() == it )
				it = bindermap.insert(std::make_pair(sid,
							(AbstractBinder*) Protocol::Create( compress ? PROTOCOL_COMPRESSBINDER : PROTOCOL_BINDER ))).first;
			if (!SizePolicy((*it).second->size() + oct.size() + 64))
			{
				Send( (*it).first, (*it).second);
				(*it).second->clear();
			}
			(*it).second->bind(oct);
			return true;
		}

		bool AccumulateSend( Protocol::Manager::Session::ID sid,const Protocol & p )
		{
			return AccumulateSend( sid, &p );
		}

		bool CompressSend( Protocol::Manager::Session::ID sid,const Protocol * p )
		{
			if( compress )
			{
				CompressBinder binder;
				binder.bind( p );
				return Send( sid, &binder );
			}
			else
				return Send( sid, p );
		}

		bool CompressSend( Protocol::Manager::Session::ID sid,const Protocol & p )
		{
			return CompressSend(sid, &p);
		}
	};

};
#endif
