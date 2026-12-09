#include "AEConfig.h"
#include "AE_EffectVers.h"

#ifndef AE_OS_WIN
	#include <AE_General.r>
#endif

resource 'PiPL' (16000) {
	{
		Kind {
			AEEffect
		},
		Name {
			"iPhone HDR to SDR"
		},
		Category {
			"Color Correction"
		},
#ifdef AE_OS_WIN
    #if defined(AE_PROC_INTELx64)
		CodeWin64X86 {"EffectMain"},
    #elif defined(AE_PROC_ARM64)
		CodeWinARM64 {"EffectMain"},
    #endif
#elif defined(AE_OS_MAC)
		CodeMacIntel64 {"EffectMain"},
		CodeMacARM64 {"EffectMain"},
#endif
		AE_PiPL_Version {
			2,
			0
		},
		AE_Effect_Spec_Version {
			PF_PLUG_IN_VERSION,
			PF_PLUG_IN_SUBVERS
		},
		AE_Effect_Version {
			524289	/* PF_VERSION(1,0,0,PF_Stage_DEVELOP,1) */
		},
		AE_Effect_Info_Flags {
			0
		},
		/* DEEP_COLOR_AWARE | PIX_INDEPENDENT | USE_OUTPUT_EXTENT */
		AE_Effect_Global_OutFlags {
			0x02000440
		},
		/* SUPPORTS_SMART_RENDER | FLOAT_COLOR_AWARE | SUPPORTS_THREADED_RENDERING */
		AE_Effect_Global_OutFlags_2 {
			0x08001400
		},
		AE_Effect_Match_Name {
			"VIBE iPhoneHDRtoSDR"
		},
		AE_Reserved_Info {
			0
		},
		AE_Effect_Support_URL {
			"https://www.itu.int/pub/R-REP-BT.2446"
		}
	}
};
