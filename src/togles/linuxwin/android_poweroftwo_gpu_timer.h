// Internal to Android ToGLES. All methods run on the rendering/context-owner thread.
#ifndef ANDROID_POWEROF_TWO_GPU_TIMER_H
#define ANDROID_POWEROF_TWO_GPU_TIMER_H

#include <dlfcn.h>
#include "android_gpu_timer_broker.h"

class CPowerOfTwoGpuTimer
{
	enum { Slots = 4, SampleStride = 8, ReportFrames = 120 };
	#define TIMER_PROC(name, args) void (_APIENTRY *name) args;
	GLM_ANDROID_TIMER_FUNCTIONS(TIMER_PROC)
	#undef TIMER_PROC

	GLMContext *m_context;
	CAndroidGpuTimerBroker *m_broker;
	uint64 m_epoch;
	int m_active;
	void *m_owner, *m_sdl;
	SDL_GLContext (SDLCALL *m_current)();
	const char *m_unavailable;
	GLuint m_ids[Slots];
	unsigned m_issued[Slots], m_pending, m_stale, m_next, m_serial, m_skip;
	unsigned m_frames, m_valid, m_width, m_height, m_mode;
	int m_srcW, m_srcH, m_dstW, m_dstH;
	double m_sumNs, m_last;
	bool m_sampled, m_retiring;

	bool Current() const { return m_broker && m_broker->Live() && m_owner && m_current && m_owner == m_current(); }

	void Abandon()
	{
		memset( m_ids, 0, sizeof(m_ids) );
		m_pending = m_stale = m_next = 0;
		m_active = -1;
		Invalidate();
	}

	bool Observe()
	{
		if ( !m_broker || !m_broker->Live() ) { Abandon(); return false; }
		if ( !Current() ) { Invalidate(); return false; }
		m_broker->Observe();
		if ( m_epoch != m_broker->Epoch() )
		{
			m_epoch = m_broker->Epoch();
			Invalidate( false ); // including aggregates collected before another timer consumed disjoint
			return false;
		}
		return true;
	}

	void Invalidate( bool restartReport = true )
	{
		// Do not wait for or reuse outstanding names. Drain them as stale when ready.
		m_stale = m_pending;
		if ( restartReport ) m_frames = 0;
		m_valid = m_skip = 0;
		m_sumNs = 0.0;
	}

	void Poll()
	{
		Observe();
		if ( !Current() ) return;
		unsigned valid = 0;
		double sum = 0.0;
		for ( unsigned i = 0; i < Slots; ++i )
		{
			const unsigned bit = 1u << i;
			if ( (int)i == m_active || !(m_pending & bit) || m_issued[i] == m_serial ) continue;
			GLuint ready = 0;
			glGetQueryObjectuivEXT( m_ids[i], GL_QUERY_RESULT_AVAILABLE, &ready );
			if ( !ready ) continue;
			if ( !(m_stale & bit) )
			{
				GLuint64 ns = 0;
				glGetQueryObjectui64vEXT( m_ids[i], GL_QUERY_RESULT, &ns );
				sum += (double)ns;
				++valid;
			}
			m_pending &= ~bit;
			m_stale &= ~bit;
		}
		// Read after availability/results. A disjoint invalidates even results that
		// became ready during this poll, plus every older outstanding sample.
		if ( Observe() ) { m_valid += valid; m_sumNs += sum; }
	}

	void OpenQueries()
	{
		// Called only for the actual SDL context presenting this frame. A native
		// replacement on Android resume need not update the launcher's main handle.
		typedef SDL_bool (SDLCALL *HasExtension)(const char *);
		HasExtension has = reinterpret_cast<HasExtension>( dlsym( m_sdl, "SDL_GL_ExtensionSupported" ) );
		m_unavailable = "EXT_disjoint_timer_query unavailable";
		if ( !has || !has("GL_EXT_disjoint_timer_query") ) return;
		m_unavailable = "missing EXT timer entry point";
		bool ok = true;
		#define LOAD_TIMER_PROC(name, args) name = reinterpret_cast<decltype(name)>( VoidFnPtrLookup_GlMgr(#name, ok, false) ); if ( !name ) return;
		GLM_ANDROID_TIMER_FUNCTIONS(LOAD_TIMER_PROC)
		#undef LOAD_TIMER_PROC
		GLint bits = 0;
		glGetQueryivEXT( GL_TIME_ELAPSED_EXT, GL_QUERY_COUNTER_BITS, &bits );
		if ( !bits ) { m_unavailable = "no elapsed-time counter"; return; }
		m_unavailable = NULL;
	}

public:
	CPowerOfTwoGpuTimer( GLMContext *context ) : m_context(context), m_broker(NULL), m_epoch(0), m_active(-1),
		m_owner(NULL), m_current(NULL), m_unavailable("no current context"),
		m_pending(0), m_stale(0), m_next(0), m_serial(0), m_skip(0), m_frames(0), m_valid(0),
		m_width(0), m_height(0), m_mode(0), m_srcW(0), m_srcH(0), m_dstW(0), m_dstH(0),
		m_sumNs(0), m_last(0), m_sampled(false), m_retiring(false)
	{
		memset( m_ids, 0, sizeof(m_ids) );
		// ToGLES doesn't link SDL. Use the already loaded launcher library, not
		// the system EGL default (the launcher may be using ANGLE).
		m_sdl = dlopen( "libSDL2.so", RTLD_NOW | RTLD_NOLOAD );
		if ( m_sdl ) m_current = reinterpret_cast<decltype(m_current)>( dlsym( m_sdl, "SDL_GL_GetCurrentContext" ) );
	}

	~CPowerOfTwoGpuTimer() { if ( m_broker ) m_broker->Release(); if ( m_sdl ) dlclose( m_sdl ); }
	bool Retiring() const { return m_retiring; }
	bool Release( bool presenting )
	{
		m_retiring = true;
		if ( m_broker && !m_broker->Live() ) { Abandon(); return true; }
		if ( !m_ids[0] ) return true;
		if ( !Current() )
		{
			// At a render-thread Present a different non-null context means the
			// window context was replaced. Abandon old names, never delete them here.
			return presenting && m_current && m_current() != NULL;
		}
		End(); // close only a verified owned active query before deleting names
		glDeleteQueriesEXT( Slots, m_ids ); // deletion of ended, pending queries needs no result read
		return true;
	}

	bool Begin( const GLMRect &src, const GLMRect &dst )
	{
		if ( m_retiring || m_unavailable || !m_last ) return false;
		if ( !Observe() || m_active >= 0 ) return false;
		const int sw = src.xmax - src.xmin, sh = src.ymax - src.ymin;
		const int dw = dst.xmax - dst.xmin, dh = dst.ymax - dst.ymin;
		if ( sw != m_srcW || sh != m_srcH || dw != m_dstW || dh != m_dstH )
		{
			Invalidate();
			m_srcW = sw; m_srcH = sh; m_dstW = dw; m_dstH = dh;
		}
		if ( m_sampled || (m_skip && --m_skip) ) return false;
		m_skip = SampleStride;
		m_sampled = true;
		if ( (m_pending & (1u << m_next)) || !Current() ) return false;
		GLint active = 0;
		glGetQueryivEXT( GL_TIME_ELAPSED_EXT, GL_CURRENT_QUERY, &active );
		if ( active ) return false; // don't end another profiler's elapsed query
		if ( !m_ids[0] )
		{
			glGenQueriesEXT( Slots, m_ids );
			if ( !m_ids[0] ) { m_unavailable = "could not allocate timer queries"; return false; }
		}
		m_active = m_next;
		m_issued[m_next] = m_serial;
		m_pending |= 1u << m_next;
		glBeginQueryEXT( GL_TIME_ELAPSED_EXT, m_ids[m_next] );
		m_next = (m_next + 1) % Slots;
		return true;
	}
	void End()
	{
		if ( m_active < 0 ) return;
		Observe(); // disjoint still requires ending our query, but reset must never end a replacement's
		if ( m_active < 0 ) return;
		if ( !Current() ) return; // temporary switch: retain the slot for owner cleanup
		GLint active = 0;
		if ( Current() )
		{
			glGetQueryivEXT( GL_TIME_ELAPSED_EXT, GL_CURRENT_QUERY, &active );
			if ( (GLuint)active == m_ids[m_active] ) glEndQueryEXT( GL_TIME_ELAPSED_EXT );
		}
		if ( (GLuint)active != m_ids[m_active] ) m_stale |= 1u << m_active;
		m_active = -1;
	}

	void Present( unsigned width, unsigned height, unsigned mode )
	{
		void *current = m_current ? m_current() : NULL;
		if ( current && (current != m_owner || !m_broker || !m_broker->Live()) )
		{
			// Replacement/reset retires the shared lifecycle, including the other timer.
			if ( m_broker && m_broker->Live() ) m_broker->Invalidate();
			if ( m_broker ) m_broker->Release();
			m_broker = m_context->GetGpuTimerBroker( current );
			if ( m_broker ) { m_broker->AddRef(); m_epoch = m_broker->Epoch(); }
			m_owner = current;
			Abandon();
			m_last = 0;
			OpenQueries();
		}
		if ( !m_unavailable ) Observe();
		const double now = Plat_FloatTime(), dt = now - m_last;
		const bool boundary = (!current && m_owner) || !m_last || width != m_width || height != m_height || mode != m_mode || dt <= 0 || dt > 0.5;
		m_last = now;
		m_sampled = false;
		if ( boundary )
		{
			Invalidate();
			m_width = width; m_height = height; m_mode = mode;
		}
		else
		{
			if ( m_pending && !(m_serial % 4) ) Poll();
			if ( ++m_frames == ReportFrames )
			{
				if ( m_unavailable || !m_valid )
					Msg( "[ClientiumRenderGPU] _rt_PowerOfTwoFB final blit: render %ux%u mode 0x%x, valid=0, mean unavailable (%s)\n", width, height, mode, m_unavailable ? m_unavailable : "no valid samples" );
				else
					Msg( "[ClientiumRenderGPU] _rt_PowerOfTwoFB final blit: render %ux%u mode 0x%x, %dx%d -> %dx%d, valid=%u, mean %.4f ms/blit\n", width, height, mode, m_srcW, m_srcH, m_dstW, m_dstH, m_valid, m_sumNs / (1e6 * m_valid) );
				Invalidate(); // late results from this report must not enter the next one
			}
		}
		++m_serial;
	}
};
#endif
