@echo off
chcp 65001 >nul
setlocal

set "PG=D:\GAMES\botn_localization_probe\tools\PortableGit"
set "HOME=D:\GAMES\botn_localization_probe\git_home"
set "GIT_CONFIG_GLOBAL=%HOME%\.gitconfig"
set "PATH=%PG%\mingw64\bin;%PG%\cmd;%PATH%"

cd /d "D:\GAMES\botn_localization_probe\repo\BOTN-zh"

echo ============================================
echo  正在推送到 GitHub: masttter1210/BOTN-zh
echo ============================================
echo.
echo 如果弹出浏览器，请登录 GitHub 并授权。
echo 推送完成后本窗口会显示结果，按任意键关闭。
echo.

git push -u origin main

echo.
echo ============================================
echo  结束（退出码 %ERRORLEVEL%）
echo ============================================
pause
