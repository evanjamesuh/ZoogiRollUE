@echo off
tasklist /FO CSV /NH > C:\dev\ios\tasklist.txt
wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value >> C:\dev\ios\tasklist.txt
