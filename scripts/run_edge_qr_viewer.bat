@echo off
setlocal
set ROOT_DIR=%~dp0..
cd /d "%ROOT_DIR%\src\digua_edge_vision\host"
python qr_camera_viewer.py %*
