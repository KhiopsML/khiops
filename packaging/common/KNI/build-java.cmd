@echo off
javac -cp jna.jar java\KNIRecodeFile.java java\KNI.java
if errorlevel 1 exit /b %errorlevel%
jar cf kni.jar -C java KNI.class -C java KNIRecodeFile.class
if errorlevel 1 exit /b %errorlevel%
