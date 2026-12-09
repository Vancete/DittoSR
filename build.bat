@echo off
rem Builds build\amd_fidelityfx_dx12.dll, build\amd_fidelityfx_loader_dx12.dll and build\amd_fidelityfx_vk.dll (DittoSR:
rem one DLL, D3D12 and Vulkan, under the three names games load; as build\nvngx.dll, DittoSR on D3D11 for OptiScaler's
rem custom DLSS), build\libxess.dll (DittoSR in place of XeSS), build\harness.exe (the offline test) and
rem build\DittoSRLoader.exe (the loader, by loader\build.bat).
rem Needs Visual Studio's C++ tools, the Windows SDK's dxc (DXIL) and fxc (D3D11's DXBC), and a dxc with SPIR-V (the
rem Vulkan shaders): the DirectXShaderCompiler release in tools\dxc\ (bin\x64\dxc.exe) or the Vulkan SDK's (%VULKAN_SDK%\Bin\dxc.exe).
setlocal
set "ROOT=%~dp0"
set "OUT=%ROOT%build"
if not exist "%OUT%\gen" mkdir "%OUT%\gen"
if not exist "%OUT%\obj" mkdir "%OUT%\obj"

if defined VCToolsInstallDir goto :tools
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%i"
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
:tools
set DXC=dxc.exe
where dxc.exe >nul 2>nul || set DXC="%WindowsSdkVerBinPath%x64\dxc.exe"
set "SPV=%ROOT%tools\dxc\bin\x64\dxc.exe"
if not exist "%SPV%" set "SPV=%VULKAN_SDK%\Bin\dxc.exe"
if not exist "%SPV%" (echo no dxc with SPIR-V: put the DirectXShaderCompiler release in tools\dxc\ or install the Vulkan SDK & exit /b 1)
set FXC=fxc.exe
where fxc.exe >nul 2>nul || set FXC="%WindowsSdkVerBinPath%x64\fxc.exe"

rem D3D12 (DXIL)
for %%s in (convert motion upscale sharpen aoprep aofilter aotemporal aocompose aolut aocacao aocurve aoatrous aolocal aorecon fg_field fg_splat fg_warp) do (
  %DXC% -nologo -T cs_6_0 -E main -O3 -Fh "%OUT%\gen\cs_%%s.h" -Vn g_cs_%%s "%ROOT%shaders\%%s.hlsl" || exit /b 1
)
rem the frame generation's splat, its second pass: the winners' fields
%DXC% -nologo -T cs_6_0 -D FG_SPLAT_MOTION=1 -E main -O3 -Fh "%OUT%\gen\cs_fg_splat_motion.h" -Vn g_cs_fg_splat_motion "%ROOT%shaders\fg_splat.hlsl" || exit /b 1
rem Ditto Relight: its main pass in 16 x 16 groups (CORTAO's cache advice)
%DXC% -nologo -T cs_6_0 -D AO_WG=16 -E main -O3 -Fh "%OUT%\gen\cs_aomain16.h" -Vn g_cs_aomain16 "%ROOT%shaders\aomain.hlsl" || exit /b 1
rem Ditto Relight's fused passes: its mips in one pass, CACAO's 2 passes in one
%DXC% -nologo -T cs_6_0 -E main -O3 -Fh "%OUT%\gen\cs_aomipall.h" -Vn g_cs_aomipall "%ROOT%shaders\aomipall.hlsl" || exit /b 1
%DXC% -nologo -T cs_6_0 -D CACAO_FUSED=1 -E main -O3 -Fh "%OUT%\gen\cs_aocacao2.h" -Vn g_cs_aocacao2 "%ROOT%shaders\aocacao.hlsl" || exit /b 1
rem the FP16 variants: native 16-bit types (SM 6.2), picked at run time where the GPU supports them
%DXC% -nologo -T cs_6_2 -enable-16bit-types -D AO_HALF=1 -D AO_WG=16 -E main -O3 -Fh "%OUT%\gen\cs_aomain16h.h" -Vn g_cs_aomain16h "%ROOT%shaders\aomain.hlsl" || exit /b 1
for %%s in (upscale sharpen) do (
  %DXC% -nologo -T cs_6_2 -enable-16bit-types -D DITTO_FP16=1 -E main -O3 -Fh "%OUT%\gen\cs_%%s16.h" -Vn g_cs_%%s16 "%ROOT%shaders\%%s.hlsl" || exit /b 1
)
rem the anti-shimmer variants of the upscale (D3D12; picked when anti_shimmer > 0 - none of its cost otherwise)
%DXC% -nologo -T cs_6_0 -D ANTI_SHIMMER=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale_as.h" -Vn g_cs_upscale_as "%ROOT%shaders\upscale.hlsl" || exit /b 1
%DXC% -nologo -T cs_6_2 -enable-16bit-types -D DITTO_FP16=1 -D ANTI_SHIMMER=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale16_as.h" -Vn g_cs_upscale16_as "%ROOT%shaders\upscale.hlsl" || exit /b 1
rem the 1x variants of the four (D3D12): the motion pass fused in (FUSED_MOTION)
%DXC% -nologo -T cs_6_0 -D FUSED_MOTION=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale_fm.h" -Vn g_cs_upscale_fm "%ROOT%shaders\upscale.hlsl" || exit /b 1
%DXC% -nologo -T cs_6_0 -D FUSED_MOTION=1 -D ANTI_SHIMMER=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale_as_fm.h" -Vn g_cs_upscale_as_fm "%ROOT%shaders\upscale.hlsl" || exit /b 1
%DXC% -nologo -T cs_6_2 -enable-16bit-types -D DITTO_FP16=1 -D FUSED_MOTION=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale16_fm.h" -Vn g_cs_upscale16_fm "%ROOT%shaders\upscale.hlsl" || exit /b 1
%DXC% -nologo -T cs_6_2 -enable-16bit-types -D DITTO_FP16=1 -D FUSED_MOTION=1 -D ANTI_SHIMMER=1 -E main -O3 -Fh "%OUT%\gen\cs_upscale16_as_fm.h" -Vn g_cs_upscale16_as_fm "%ROOT%shaders\upscale.hlsl" || exit /b 1
rem the in-game menu (overlay.cpp): a vertex and a pixel shader
%DXC% -nologo -T vs_6_0 -E vs -O3 -Fh "%OUT%\gen\ov_vs.h" -Vn g_ov_vs "%ROOT%shaders\overlay.hlsl" || exit /b 1
%DXC% -nologo -T ps_6_0 -E ps -O3 -Fh "%OUT%\gen\ov_ps.h" -Vn g_ov_ps "%ROOT%shaders\overlay.hlsl" || exit /b 1
rem Vulkan (SPIR-V): one descriptor set - b0 the constants at 0, t0-t7 at 10, u0-u2 at 20, s0 at 30 (dittosr_vk.cpp)
set SPVF=-nologo -spirv -fspv-target-env=vulkan1.1 -fvk-b-shift 0 0 -fvk-t-shift 10 0 -fvk-u-shift 20 0 -fvk-s-shift 30 0 -D DITTO_VK=1 -T cs_6_0 -E main -O3
for %%s in (convert motion aoprep aofilter aotemporal aocompose aolut aocacao aomipall aocurve aoatrous aolocal) do (
  "%SPV%" %SPVF% -Fh "%OUT%\gen\spv_%%s.h" -Vn g_spv_%%s "%ROOT%shaders\%%s.hlsl" || exit /b 1
)
"%SPV%" %SPVF% -DAO_WG=16 -Fh "%OUT%\gen\spv_aomain16.h" -Vn g_spv_aomain16 "%ROOT%shaders\aomain.hlsl" || exit /b 1
"%SPV%" %SPVF% -DCACAO_FUSED=1 -Fh "%OUT%\gen\spv_aocacao2.h" -Vn g_spv_aocacao2 "%ROOT%shaders\aocacao.hlsl" || exit /b 1
rem the upscale (fused, or a debug view) and the sharpening write the game's output: once per output format, the upscale
rem once more per history format (RGB10A2, RGBA16F) - always with the anti-shimmer (its strength 0 turns it off)
for %%f in (rgba16f rgba8 rgb10a2 r11g11b10f rgba32f) do (
  "%SPV%" %SPVF% -DOUTFMT=\"%%f\" -Fh "%OUT%\gen\spv_sharpen_%%f.h" -Vn g_spv_sharpen_%%f "%ROOT%shaders\sharpen.hlsl" || exit /b 1
  "%SPV%" %SPVF% -DANTI_SHIMMER=1 -DHISTFMT=\"rgb10a2\" -DOUTFMT=\"%%f\" -Fh "%OUT%\gen\spv_upscale_h10_%%f.h" -Vn g_spv_upscale_h10_%%f "%ROOT%shaders\upscale.hlsl" || exit /b 1
  "%SPV%" %SPVF% -DANTI_SHIMMER=1 -DHISTFMT=\"rgba16f\" -DOUTFMT=\"%%f\" -Fh "%OUT%\gen\spv_upscale_h16_%%f.h" -Vn g_spv_upscale_h16_%%f "%ROOT%shaders\upscale.hlsl" || exit /b 1
)

rem D3D11 (DXBC, SM 5.0 by fxc): the core passes - the upscale with and without the anti-shimmer, at 1x the motion pass
rem fused in
set FXCF=/nologo /T cs_5_0 /E main /O3
for %%s in (convert motion upscale sharpen) do (
  %FXC% %FXCF% /Fh "%OUT%\gen\cs11_%%s.h" /Vn g_cs11_%%s "%ROOT%shaders\%%s.hlsl" >nul || exit /b 1
)
%FXC% %FXCF% /DANTI_SHIMMER=1 /Fh "%OUT%\gen\cs11_upscale_as.h" /Vn g_cs11_upscale_as "%ROOT%shaders\upscale.hlsl" >nul || exit /b 1
%FXC% %FXCF% /DFUSED_MOTION=1 /Fh "%OUT%\gen\cs11_upscale_fm.h" /Vn g_cs11_upscale_fm "%ROOT%shaders\upscale.hlsl" >nul || exit /b 1
%FXC% %FXCF% /DFUSED_MOTION=1 /DANTI_SHIMMER=1 /Fh "%OUT%\gen\cs11_upscale_as_fm.h" /Vn g_cs11_upscale_as_fm "%ROOT%shaders\upscale.hlsl" >nul || exit /b 1

rem one DLL: the FidelityFX API (D3D12, Vulkan) and NGX's D3D11 exports (as nvngx.dll: OptiScaler's custom DLSS)
cl /nologo /std:c++17 /O2 /MT /W3 /EHsc /LD /I"%ROOT%src" /I"%OUT%\gen" /I"%ROOT%third_party\vulkan\include" "%ROOT%src\ffx_dll.cpp" ^
   "%ROOT%src\dittosr.cpp" "%ROOT%src\dittosr_vk.cpp" "%ROOT%src\fg.cpp" "%ROOT%src\common.cpp" "%ROOT%src\overlay.cpp" ^
   "%ROOT%src\opti_plugin.cpp" "%ROOT%src\dittosr_dx11.cpp" "%ROOT%src\ngx_dll.cpp" /Fo"%OUT%\obj\\" ^
   /Fe"%OUT%\amd_fidelityfx_dx12.dll" ^
   /link d3d12.lib dxgi.lib user32.lib gdi32.lib || exit /b 1
copy /y "%OUT%\amd_fidelityfx_dx12.dll" "%OUT%\amd_fidelityfx_loader_dx12.dll" >nul || exit /b 1
copy /y "%OUT%\amd_fidelityfx_dx12.dll" "%OUT%\amd_fidelityfx_vk.dll" >nul || exit /b 1
copy /y "%OUT%\amd_fidelityfx_dx12.dll" "%OUT%\nvngx.dll" >nul || exit /b 1
rem the libxess.dll proxy (XeSS on D3D12; the game's own XeSS renamed libxess_orig.dll behind it)
if not exist "%OUT%\obj_xess" mkdir "%OUT%\obj_xess"
cl /nologo /std:c++17 /O2 /MT /W3 /EHsc /LD /I"%ROOT%src" /I"%OUT%\gen" "%ROOT%src\xess_dll.cpp" "%ROOT%src\dittosr.cpp" ^
   "%ROOT%src\common.cpp" "%ROOT%src\overlay.cpp" /Fo"%OUT%\obj_xess\\" /Fe"%OUT%\libxess.dll" /link d3d12.lib dxgi.lib user32.lib gdi32.lib || exit /b 1

cl /nologo /std:c++17 /O2 /MT /W3 /EHsc /I"%ROOT%src" /I"%ROOT%test" /I"%ROOT%third_party\vulkan\include" "%ROOT%test\harness.cpp" ^
   /Fo"%OUT%\obj\\" /Fe"%OUT%\harness.exe" /link d3d12.lib d3d11.lib dxgi.lib || exit /b 1
call "%ROOT%loader\build.bat" || exit /b 1
echo built %OUT%\amd_fidelityfx_dx12.dll, amd_fidelityfx_loader_dx12.dll, amd_fidelityfx_vk.dll, nvngx.dll, libxess.dll, harness.exe
