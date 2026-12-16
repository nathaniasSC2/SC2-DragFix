; Every Direct3D 9 export jumps straight to the real d3d9.dll. The order matches kExports in sc2dragfix.cpp.
EXTERN g_fn:QWORD

PASS MACRO name, index
name PROC
    jmp qword ptr [g_fn + index*8]
name ENDP
ENDM

.code
PASS Direct3DCreate9, 0
PASS Direct3DCreate9Ex, 1
PASS Direct3DCreate9On12, 2
PASS Direct3DCreate9On12Ex, 3
PASS Direct3DShaderValidatorCreate9, 4
PASS Direct3D9EnableMaximizedWindowedModeShim, 5
PASS D3DPERF_BeginEvent, 6
PASS D3DPERF_EndEvent, 7
PASS D3DPERF_GetStatus, 8
PASS D3DPERF_QueryRepeatFrame, 9
PASS D3DPERF_SetMarker, 10
PASS D3DPERF_SetOptions, 11
PASS D3DPERF_SetRegion, 12
PASS DebugSetLevel, 13
PASS DebugSetMute, 14
PASS PSGPError, 15
PASS PSGPSampleTexture, 16
END
