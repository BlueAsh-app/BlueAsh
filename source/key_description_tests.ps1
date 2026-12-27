$ErrorActionPreference='Stop'
function Assert($ok,$name){if(!$ok){throw $name}}
Add-Type -AssemblyName System.Web.Extensions,System.Drawing,System.Windows.Forms
$dll=Join-Path $PSScriptRoot '../companion/CompanionUI.dll';Add-Type -Path $dll
Add-Type -TypeDefinition 'using System;using System.Collections;using System.Reflection;public static class KeyDescriptionTest{public static string Read(Hashtable local,Hashtable english){return (string)typeof(ModePulse.Quests).GetMethod("KeyDescription",BindingFlags.Static|BindingFlags.NonPublic).Invoke(null,new object[]{local,english,"test",null});}}' -ReferencedAssemblies System.Web.Extensions,System.Windows.Forms,System.Drawing,$dll
$english=@{'test Description'='English key description.'}
foreach($locale in 'ko','en','zh-CN','ja','ru','es','pt-BR','de','fr','it','pl','tr','zh-TW'){
 $local=@{'test Description'=('Localized description '+$locale)}
 Assert ([KeyDescriptionTest]::Read($local,$english) -eq $local['test Description']) ('Localized description has priority: '+$locale)
}
Assert ([KeyDescriptionTest]::Read(@{},$english) -eq 'English key description.') 'Missing localized field falls back to English'
Assert ([KeyDescriptionTest]::Read(@{'test Description'='  '},$english) -eq 'English key description.') 'Empty localized field falls back to English'
Assert ([KeyDescriptionTest]::Read($null,$english) -eq 'English key description.') 'Missing localization dictionary falls back to English'
Assert ([KeyDescriptionTest]::Read($english,$english) -eq 'English key description.') 'API English fallback is kept instead of hidden'
Assert ([KeyDescriptionTest]::Read(@{},@{}) -eq '') 'No description in either API stays empty without invented text'
# companion/item-names.ko.json fills only what tarkov.dev leaves in English
$ours=(New-Object Web.Script.Serialization.JavaScriptSerializer).DeserializeObject([IO.File]::ReadAllText((Join-Path $PSScriptRoot '../companion/item-names.ko.json')))
Assert ($ours.Count -gt 390) 'Korean item names load'
foreach($k in $ours.Keys){Assert ("$($ours[$k])".Trim().Length -gt 0 -and $k -match '^[0-9a-f]{24}( Description)?$') ('Item name entry '+$k)}
if([ModePulse.I18n]::Language -eq 'ko'){$n=@{'a Name'='Iron key';'b Name'='철문 열쇠'};[ModePulse.Quests].GetMethod('OurItems',[Reflection.BindingFlags]'Static,NonPublic').Invoke($null,@($n,@{a='쇠 열쇠';b='X';'c Description'='설명'}))|Out-Null
 Assert ($n['a Name'] -eq '쇠 열쇠' -and $n['b Name'] -eq '철문 열쇠' -and $n['c Description'] -eq '설명') 'English names are replaced, Korean ones kept'}
'PASS: localized priority across 13 locales, missing/blank localization English fallback, existing English preserved'
