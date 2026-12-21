@echo off
rem Génère LivePoule.exe (autonome) et le publie dans ..\www\livepoule,
rem d'où BellePoule le sert. À lancer sous Windows avec Python 3 (Tkinter inclus).
setlocal
cd /d "%~dp0"

rem Interpréteur : "py" par défaut, surchargeable (le workflow GitHub impose "python").
rem Le lanceur "py" choisit la version la plus récente installée, or l'exe doit être
rem construit avec un Python classique (pas free-threaded).
if not defined PYTHON set PYTHON=py

%PYTHON% -m pip install --quiet pyinstaller qrcode cryptography || exit /b 1

%PYTHON% -m PyInstaller --noconfirm --clean --onefile --windowed ^
    --name LivePoule ^
    --icon "%~dp0..\..\resources\cocotte2.ico" ^
    --distpath ..\www\livepoule ^
    --workpath build ^
    --specpath build ^
    livepoule_tk.py || exit /b 1

rmdir /s /q build
echo LivePoule.exe publié dans ..\www\livepoule
