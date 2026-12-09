// iPhoneHDRtoSDR.cpp - SmartFX effect, 8/16/32 bpc, multithreaded via AE iterate suites.

#include "iPhoneHDRtoSDR.h"
#include "HdrToSdrMath.h"

#include <cstdio>

namespace {

struct RenderCtx {
	hdr2sdr::Prepared p;
};

template <typename T> inline double toUnit(T v);
template <> inline double toUnit<A_u_char>(A_u_char v)        { return v / double(PF_MAX_CHAN8); }
template <> inline double toUnit<A_u_short>(A_u_short v)      { return v / double(PF_MAX_CHAN16); }
template <> inline double toUnit<PF_FpShort>(PF_FpShort v)    { return double(v); }

template <typename T> inline T fromUnit(double v);
template <> inline A_u_char fromUnit<A_u_char>(double v)
{
	v = v * PF_MAX_CHAN8 + 0.5;
	return (A_u_char)(v < 0 ? 0 : (v > PF_MAX_CHAN8 ? PF_MAX_CHAN8 : v));
}
template <> inline A_u_short fromUnit<A_u_short>(double v)
{
	v = v * PF_MAX_CHAN16 + 0.5;
	return (A_u_short)(v < 0 ? 0 : (v > PF_MAX_CHAN16 ? PF_MAX_CHAN16 : v));
}
template <> inline PF_FpShort fromUnit<PF_FpShort>(double v) { return (PF_FpShort)v; }

template <typename PixelT, typename ChanT>
PF_Err PixelFunc(void *refcon, A_long, A_long, PixelT *inP, PixelT *outP)
{
	const RenderCtx *ctx = static_cast<const RenderCtx *>(refcon);
	const double in[3] = { toUnit<ChanT>(inP->red), toUnit<ChanT>(inP->green), toUnit<ChanT>(inP->blue) };
	double out[3];
	hdr2sdr::process(ctx->p, in, out);
	outP->alpha = inP->alpha;
	outP->red   = fromUnit<ChanT>(out[0]);
	outP->green = fromUnit<ChanT>(out[1]);
	outP->blue  = fromUnit<ChanT>(out[2]);
	return PF_Err_NONE;
}

PF_Err About(PF_InData *in_data, PF_OutData *out_data, PF_ParamDef *[], PF_LayerDef *)
{
	AEGP_SuiteHandler suites(in_data->pica_basicP);
	suites.ANSICallbacksSuite1()->sprintf(out_data->return_msg,
		"%s v%d.%d\r"
		"HLG (iPhone HDR, BT.2100) to SDR Rec.709 for unmanaged projects.\r"
		"Tone mapping: ITU-R BT.2446 Method A.",
		PLUGIN_NAME, MAJOR_VERSION, MINOR_VERSION);
	return PF_Err_NONE;
}

PF_Err GlobalSetup(PF_InData *, PF_OutData *out_data, PF_ParamDef *[], PF_LayerDef *)
{
	out_data->my_version = PF_VERSION(MAJOR_VERSION, MINOR_VERSION, BUG_VERSION, STAGE_VERSION, BUILD_VERSION);
	out_data->out_flags  = PF_OutFlag_DEEP_COLOR_AWARE | PF_OutFlag_PIX_INDEPENDENT | PF_OutFlag_USE_OUTPUT_EXTENT;
	out_data->out_flags2 = PF_OutFlag2_SUPPORTS_SMART_RENDER | PF_OutFlag2_FLOAT_COLOR_AWARE |
	                       PF_OutFlag2_SUPPORTS_THREADED_RENDERING;
	return PF_Err_NONE;
}

PF_Err ParamsSetup(PF_InData *in_data, PF_OutData *out_data, PF_ParamDef *[], PF_LayerDef *)
{
	PF_Err err = PF_Err_NONE;
	PF_ParamDef def;

	AEFX_CLR_STRUCT(def);
	PF_ADD_POPUP("Tone Mapping", TONEMAP_COUNT, TONEMAP_BT2446A,
		"BT.2446 Method A|Clip (203 nit = 100%)", DISK_TONEMAP);

	AEFX_CLR_STRUCT(def);
	PF_ADD_POPUP("Input Decode", MATRIX_COUNT, MATRIX_AS_IS,
		"BT.2020 (as decoded)|Fix BT.709 matrix decode", DISK_MATRIX);

	AEFX_CLR_STRUCT(def);
	PF_ADD_FLOAT_SLIDERX("HDR Peak (nits)", 100, 10000, 400, 4000, 1000,
		PF_Precision_INTEGER, 0, 0, DISK_PEAK);

	AEFX_CLR_STRUCT(def);
	PF_ADD_FLOAT_SLIDERX("Exposure (stops)", -6, 6, -3, 3, 0,
		PF_Precision_HUNDREDTHS, 0, 0, DISK_EXPOSURE);

	AEFX_CLR_STRUCT(def);
	PF_ADD_FLOAT_SLIDERX("Saturation", 0, 2, 0, 2, 1,
		PF_Precision_HUNDREDTHS, 0, 0, DISK_SATURATION);

	AEFX_CLR_STRUCT(def);
	PF_ADD_POPUP("Output", OUTPUT_COUNT, OUTPUT_BT1886,
		"Rec.709 (BT.1886 2.4)|sRGB|Gamma 2.2", DISK_OUTPUT);

	out_data->num_params = PARAM_COUNT;
	return err;
}

PF_Err PreRender(PF_InData *in_data, PF_OutData *, PF_PreRenderExtra *extra)
{
	PF_Err err = PF_Err_NONE;
	PF_RenderRequest req = extra->input->output_request;
	PF_CheckoutResult in_result;

	ERR(extra->cb->checkout_layer(in_data->effect_ref, PARAM_INPUT, PARAM_INPUT, &req,
		in_data->current_time, in_data->time_step, in_data->time_scale, &in_result));

	if (!err) {
		extra->output->result_rect     = in_result.result_rect;
		extra->output->max_result_rect = in_result.max_result_rect;
	}
	return err;
}

PF_Err CheckoutSettings(PF_InData *in_data, hdr2sdr::Settings &s)
{
	PF_Err err = PF_Err_NONE, err2 = PF_Err_NONE;
	PF_ParamDef pd[PARAM_COUNT];

	for (int i = PARAM_TONEMAP; i < PARAM_COUNT; ++i) {
		AEFX_CLR_STRUCT(pd[i]);
		ERR(PF_CHECKOUT_PARAM(in_data, i, in_data->current_time, in_data->time_step, in_data->time_scale, &pd[i]));
	}
	if (!err) {
		s.tonemap    = pd[PARAM_TONEMAP].u.pd.value;
		s.matrixFix  = pd[PARAM_MATRIX].u.pd.value;
		s.peakNits   = pd[PARAM_PEAK].u.fs_d.value;
		s.exposure   = pd[PARAM_EXPOSURE].u.fs_d.value;
		s.saturation = pd[PARAM_SATURATION].u.fs_d.value;
		s.output     = pd[PARAM_OUTPUT].u.pd.value;
	}
	for (int i = PARAM_TONEMAP; i < PARAM_COUNT; ++i) {
		ERR2(PF_CHECKIN_PARAM(in_data, &pd[i]));
	}
	return err;
}

PF_Err SmartRender(PF_InData *in_data, PF_OutData *out_data, PF_SmartRenderExtra *extra)
{
	PF_Err err = PF_Err_NONE, err2 = PF_Err_NONE;
	PF_EffectWorld *inW = nullptr, *outW = nullptr;

	ERR(extra->cb->checkout_layer_pixels(in_data->effect_ref, PARAM_INPUT, &inW));
	ERR(extra->cb->checkout_output(in_data->effect_ref, &outW));

	hdr2sdr::Settings s;
	ERR(CheckoutSettings(in_data, s));

	if (!err && inW && outW) {
		RenderCtx ctx;
		ctx.p = hdr2sdr::prepare(s);

		AEGP_SuiteHandler suites(in_data->pica_basicP);
		AEFX_SuiteScoper<PF_WorldSuite2> worldSuite(in_data, kPFWorldSuite, kPFWorldSuiteVersion2, out_data);

		PF_PixelFormat fmt = PF_PixelFormat_INVALID;
		ERR(worldSuite->PF_GetPixelFormat(outW, &fmt));

		PF_Point origin;
		origin.h = (A_short)(in_data->output_origin_x);
		origin.v = (A_short)(in_data->output_origin_y);

		if (!err) {
			switch (fmt) {
			case PF_PixelFormat_ARGB128:
				err = suites.IterateFloatSuite2()->iterate_origin(in_data, 0, outW->height, inW, nullptr, &origin,
					&ctx, PixelFunc<PF_PixelFloat, PF_FpShort>, outW);
				break;
			case PF_PixelFormat_ARGB64:
				err = suites.Iterate16Suite2()->iterate_origin(in_data, 0, outW->height, inW, nullptr, &origin,
					&ctx, PixelFunc<PF_Pixel16, A_u_short>, outW);
				break;
			case PF_PixelFormat_ARGB32:
				err = suites.Iterate8Suite2()->iterate_origin(in_data, 0, outW->height, inW, nullptr, &origin,
					&ctx, PixelFunc<PF_Pixel8, A_u_char>, outW);
				break;
			default:
				err = PF_Err_BAD_CALLBACK_PARAM;
				break;
			}
		}
	}

	ERR2(extra->cb->checkin_layer_pixels(in_data->effect_ref, PARAM_INPUT));
	return err;
}

} // namespace

extern "C" DllExport PF_Err PluginDataEntryFunction2(
	PF_PluginDataPtr inPtr,
	PF_PluginDataCB2 inPluginDataCallBackPtr,
	SPBasicSuite *,
	const char *,
	const char *)
{
	PF_Err result = PF_Err_INVALID_CALLBACK;
	result = PF_REGISTER_EFFECT_EXT2(inPtr, inPluginDataCallBackPtr,
		PLUGIN_NAME, PLUGIN_MATCH_NAME, PLUGIN_CATEGORY, AE_RESERVED_INFO,
		"EffectMain", "https://www.itu.int/pub/R-REP-BT.2446");
	return result;
}

PF_Err EffectMain(PF_Cmd cmd, PF_InData *in_data, PF_OutData *out_data,
                  PF_ParamDef *params[], PF_LayerDef *output, void *extra)
{
	PF_Err err = PF_Err_NONE;
	try {
		switch (cmd) {
		case PF_Cmd_ABOUT:            err = About(in_data, out_data, params, output); break;
		case PF_Cmd_GLOBAL_SETUP:     err = GlobalSetup(in_data, out_data, params, output); break;
		case PF_Cmd_PARAMS_SETUP:     err = ParamsSetup(in_data, out_data, params, output); break;
		case PF_Cmd_SMART_PRE_RENDER: err = PreRender(in_data, out_data, (PF_PreRenderExtra *)extra); break;
		case PF_Cmd_SMART_RENDER:     err = SmartRender(in_data, out_data, (PF_SmartRenderExtra *)extra); break;
		default: break;
		}
	} catch (PF_Err &e) {
		err = e;
	} catch (...) {
		err = PF_Err_INTERNAL_STRUCT_DAMAGED;
	}
	return err;
}
