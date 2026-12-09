// iPhoneHDRtoSDR - After Effects effect: HLG (BT.2100, iPhone HDR) -> SDR Rec.709.
// Works in the legacy, unmanaged project mode (Working Color Space = None):
// the layer pixels are the raw HLG-encoded R'G'B' values from the decoder.

#pragma once

#define PF_DEEP_COLOR_AWARE 1

#include "AEConfig.h"

#ifdef AE_OS_WIN
	#include <Windows.h>
#endif

#include "entry.h"
#include "AE_Effect.h"
#include "AE_EffectCB.h"
#include "AE_Macros.h"
#include "Param_Utils.h"
#include "AE_EffectCBSuites.h"
#include "AE_GeneralPlug.h"
#include "AEFX_SuiteHelper.h"
#include "AEGP_SuiteHandler.h"

#define PLUGIN_NAME        "iPhone HDR to SDR"
#define PLUGIN_MATCH_NAME  "VIBE iPhoneHDRtoSDR"
#define PLUGIN_CATEGORY    "Color Correction"

#define MAJOR_VERSION  1
#define MINOR_VERSION  0
#define BUG_VERSION    0
#define STAGE_VERSION  PF_Stage_DEVELOP   // must match AE_Effect_Version in the PiPL (524289)
#define BUILD_VERSION  1

enum {
	PARAM_INPUT = 0,
	PARAM_TONEMAP,
	PARAM_MATRIX,
	PARAM_PEAK,
	PARAM_EXPOSURE,
	PARAM_SATURATION,
	PARAM_OUTPUT,
	PARAM_COUNT
};

enum {
	DISK_TONEMAP = 1,
	DISK_MATRIX,
	DISK_PEAK,
	DISK_EXPOSURE,
	DISK_SATURATION,
	DISK_OUTPUT
};

// Popup values are 1-based in AE.
enum { TONEMAP_BT2446A = 1, TONEMAP_CLIP, TONEMAP_COUNT = TONEMAP_CLIP };
enum { MATRIX_AS_IS = 1, MATRIX_709_TO_2020, MATRIX_COUNT = MATRIX_709_TO_2020 };
enum { OUTPUT_BT1886 = 1, OUTPUT_SRGB, OUTPUT_GAMMA22, OUTPUT_COUNT = OUTPUT_GAMMA22 };

extern "C" {
	DllExport PF_Err EffectMain(
		PF_Cmd       cmd,
		PF_InData   *in_data,
		PF_OutData  *out_data,
		PF_ParamDef *params[],
		PF_LayerDef *output,
		void        *extra);
}
