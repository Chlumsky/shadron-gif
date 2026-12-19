@echo off
rem Rebuilds lib\x64 and lib\x86 giflib.lib and libimagequant.lib, and include\gif_lib.h and include\libimagequant.h, from source.
rem Requires Git and Visual Studio 2022 or newer with the C++ x64/x86 build tools.
rem
rem The libraries are built so that they do not depend on a particular toolset version or C runtime:
rem   - without /GL (no link-time code generation), so they can be linked by this or any newer MSVC toolset, with or without LTCG
rem   - with /Zl (no default library directives), so they can be linked with any CRT variant (/MT, /MTd, /MD, /MDd)
rem   - libimagequant without OpenMP (would require the vcomp runtime) and without SSE (as in its upstream MSVC configuration)
rem The library code still calls the C runtime, including POSIX names such as close and fdopen, which are resolved by OLDNAMES.lib,
rem which the linker includes by default.

setlocal
set GIFLIB_VERSION=6.1.3
set GIFLIB_REPO=https://git.code.sf.net/p/giflib/code
set LIQ_VERSION=2.18.0
set LIQ_REPO=https://github.com/ImageOptim/libimagequant.git

set LIB_DIR=%~dp0
set LIB_DIR=%LIB_DIR:~0,-1%
set INCLUDE_DIR=%LIB_DIR%\..\include
set WORK_DIR=%TEMP%\shadron-gif-libs
set GIFLIB_DIR=%WORK_DIR%\giflib-%GIFLIB_VERSION%
set LIQ_DIR=%WORK_DIR%\libimagequant-%LIQ_VERSION%
set CFLAGS=/nologo /c /TC /O2 /Oi /Gy /MT /Zl /W3 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_DEPRECATE

set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
if not exist "%VSWHERE%" (
    echo Visual Studio Installer not found
    exit /b 1
)
set VS_DIR=
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS_DIR=%%I
if not defined VS_DIR (
    echo Visual Studio with C++ build tools not found
    exit /b 1
)
set VCVARSALL="%VS_DIR%\VC\Auxiliary\Build\vcvarsall.bat"
rem vcvarsall looks for vswhere in PATH
set PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%

echo Downloading sources into %WORK_DIR%
if exist "%WORK_DIR%" rmdir /s /q "%WORK_DIR%"
mkdir "%WORK_DIR%" || exit /b 1
git -c advice.detachedHead=false clone --quiet --depth 1 --branch %GIFLIB_VERSION% %GIFLIB_REPO% "%GIFLIB_DIR%" || exit /b 1
git -c advice.detachedHead=false clone --quiet --depth 1 --branch %LIQ_VERSION% %LIQ_REPO% "%LIQ_DIR%" || exit /b 1
rem Replaces a C99 variable-length array, which MSVC does not support
git -C "%LIQ_DIR%" apply "%LIB_DIR%\libimagequant-%LIQ_VERSION%-msvc.patch" || exit /b 1

call :build x64 || exit /b 1
call :build x86 || exit /b 1

copy /y "%GIFLIB_DIR%\gif_lib.h" "%INCLUDE_DIR%\gif_lib.h" >nul || exit /b 1
copy /y "%LIQ_DIR%\libimagequant.h" "%INCLUDE_DIR%\libimagequant.h" >nul || exit /b 1
rmdir /s /q "%WORK_DIR%"
echo Done
exit /b 0

:build
setlocal
call %VCVARSALL% %1 >nul || exit /b 1
set OBJ_DIR=%WORK_DIR%\obj\%1
mkdir "%OBJ_DIR%\giflib" "%OBJ_DIR%\libimagequant" || exit /b 1
if not exist "%LIB_DIR%\%1" mkdir "%LIB_DIR%\%1"
echo Building giflib %GIFLIB_VERSION% (%1)
pushd "%GIFLIB_DIR%"
cl %CFLAGS% /Fo"%OBJ_DIR%\giflib\\" dgif_lib.c egif_lib.c gifalloc.c gif_err.c gif_font.c gif_hash.c openbsd-reallocarray.c quantize.c || (popd & echo Compilation failed & exit /b 1)
popd
lib /nologo /OUT:"%LIB_DIR%\%1\giflib.lib" "%OBJ_DIR%\giflib\*.obj" || exit /b 1
echo Building libimagequant %LIQ_VERSION% (%1)
pushd "%LIQ_DIR%"
cl %CFLAGS% /Fo"%OBJ_DIR%\libimagequant\\" pam.c mediancut.c blur.c remap.c mempool.c kmeans.c nearest.c libimagequant.c || (popd & echo Compilation failed & exit /b 1)
popd
lib /nologo /OUT:"%LIB_DIR%\%1\libimagequant.lib" "%OBJ_DIR%\libimagequant\*.obj" || exit /b 1
exit /b 0
