; Export stubs: each exported Direct3D 9 entry point is a single indirect jump through a
; pointer table that DllMain fills from d3d9_real.dll. No arguments are touched, so the
; signature does not matter and the real function sees exactly the caller's registers/stack.
EXTERN g_fn:QWORD

.code

Direct3DCreate9 PROC
    jmp qword ptr [g_fn + 0*8]
Direct3DCreate9 ENDP

Direct3DCreate9Ex PROC
    jmp qword ptr [g_fn + 1*8]
Direct3DCreate9Ex ENDP

Direct3DCreate9On12 PROC
    jmp qword ptr [g_fn + 2*8]
Direct3DCreate9On12 ENDP

Direct3DCreate9On12Ex PROC
    jmp qword ptr [g_fn + 3*8]
Direct3DCreate9On12Ex ENDP

Direct3DShaderValidatorCreate9 PROC
    jmp qword ptr [g_fn + 4*8]
Direct3DShaderValidatorCreate9 ENDP

Direct3D9EnableMaximizedWindowedModeShim PROC
    jmp qword ptr [g_fn + 5*8]
Direct3D9EnableMaximizedWindowedModeShim ENDP

D3DPERF_BeginEvent PROC
    jmp qword ptr [g_fn + 6*8]
D3DPERF_BeginEvent ENDP

D3DPERF_EndEvent PROC
    jmp qword ptr [g_fn + 7*8]
D3DPERF_EndEvent ENDP

D3DPERF_GetStatus PROC
    jmp qword ptr [g_fn + 8*8]
D3DPERF_GetStatus ENDP

D3DPERF_QueryRepeatFrame PROC
    jmp qword ptr [g_fn + 9*8]
D3DPERF_QueryRepeatFrame ENDP

D3DPERF_SetMarker PROC
    jmp qword ptr [g_fn + 10*8]
D3DPERF_SetMarker ENDP

D3DPERF_SetOptions PROC
    jmp qword ptr [g_fn + 11*8]
D3DPERF_SetOptions ENDP

D3DPERF_SetRegion PROC
    jmp qword ptr [g_fn + 12*8]
D3DPERF_SetRegion ENDP

DebugSetLevel PROC
    jmp qword ptr [g_fn + 13*8]
DebugSetLevel ENDP

DebugSetMute PROC
    jmp qword ptr [g_fn + 14*8]
DebugSetMute ENDP

PSGPError PROC
    jmp qword ptr [g_fn + 15*8]
PSGPError ENDP

PSGPSampleTexture PROC
    jmp qword ptr [g_fn + 16*8]
PSGPSampleTexture ENDP

END
