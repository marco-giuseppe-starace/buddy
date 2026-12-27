# Crea (o rimuove con -Remove) l'attivita pianificata "Monitor PC ESP32".
# Va eseguito come amministratore.
param([string]$User = [Security.Principal.WindowsIdentity]::GetCurrent().Name, [switch]$Remove)
$ErrorActionPreference = 'Stop'
$name = 'Monitor PC ESP32'
if ($Remove) {
    Stop-ScheduledTask -TaskName $name
    Unregister-ScheduledTask -TaskName $name -Confirm:$false
    "Attivita rimossa"
    exit
}
$action = New-ScheduledTaskAction -Execute "$PSScriptRoot\.venv\Scripts\pythonw.exe" -Argument "`"$PSScriptRoot\pc_monitor.py`"" -WorkingDirectory $PSScriptRoot
$trigger = New-ScheduledTaskTrigger -AtLogOn -User $User
$trigger.Delay = 'PT10S'
$principal = New-ScheduledTaskPrincipal -UserId $User -LogonType Interactive -RunLevel Highest
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable -MultipleInstances IgnoreNew -RestartCount 10 -RestartInterval (New-TimeSpan -Minutes 1) -ExecutionTimeLimit ([TimeSpan]::Zero)
Register-ScheduledTask -TaskName $name -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Description 'Invia i sensori del PC al display ESP32' -Force | Out-Null
Start-ScheduledTask -TaskName $name
"Attivita creata e avviata"
