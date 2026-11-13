@echo off
rem Starts the local test FTP server (127.0.0.1:2121, user test / password test1234). Ctrl+C to stop.
python "%~dp0test_ftp_server.py" %*
