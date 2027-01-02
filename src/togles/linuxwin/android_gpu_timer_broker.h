// Internal Android diagnostics, render/context-owner thread only.
#ifndef ANDROID_GPU_TIMER_BROKER_H
#define ANDROID_GPU_TIMER_BROKER_H

#if defined( ANDROID )
// Definitions/registry live in glmgr.cpp, not separately in each timer's TU.
// A retired record is a lifecycle epoch: scopes pin it until they unwind.
class CAndroidGpuTimerBroker
{
	CAndroidGpuTimerBroker *m_next;
	void *m_provider;
	unsigned m_refs;
	uint64 m_epoch;
	bool m_live;
	static CAndroidGpuTimerBroker *s_records;
	explicit CAndroidGpuTimerBroker( void *provider );
public:
	static CAndroidGpuTimerBroker *Acquire( void *provider );
	void AddRef() { ++m_refs; }
	void Release();
	void Invalidate() { m_live = false; ++m_epoch; }
	bool Owns( void *provider ) const { return m_live && m_provider == provider; }
	bool Live() const { return m_live; }
	uint64 Epoch() const { return m_epoch; }
	void Observe(); // only caller of GL_GPU_DISJOINT_EXT; requires validated owner/extension
};
#endif
#endif
