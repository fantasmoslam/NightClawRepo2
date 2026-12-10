param([string]$BuildDirectory=(Join-Path $PSScriptRoot '../build/nightclaw-pc'),[switch]$OfflineAudio)
$ErrorActionPreference='Stop'
$taskRoot=(Resolve-Path $BuildDirectory).Path
Add-Type -TypeDefinition 'using System;using System.Runtime.InteropServices;public static class PcDllPath{[DllImport("kernel32.dll",CharSet=CharSet.Unicode)]public static extern bool SetDllDirectory(string path);[DllImport("nightclaw-engine.dll",EntryPoint="pc_render",CallingConvention=CallingConvention.Cdecl)]public static extern void Render(float[] data,int frames);}'
[PcDllPath]::SetDllDirectory($taskRoot) | Out-Null
Add-Type -AssemblyName System.Windows.Forms
$taskAsm=[Reflection.Assembly]::LoadFile((Join-Path $taskRoot 'NightClaw.exe'))
$taskFormType=$taskAsm.GetType('NightClaw')
$taskEngine=$taskAsm.GetType('Engine')
$taskForm=[Activator]::CreateInstance($taskFormType)
$taskFlags=[Reflection.BindingFlags]'Instance,NonPublic'
$taskPanel=$taskFormType.GetField('planView',$taskFlags).GetValue($taskForm)
$taskTabs=$taskFormType.GetField('tabs',$taskFlags).GetValue($taskForm)
$taskExpanded=$taskFormType.GetField('expanded',$taskFlags).GetValue($taskForm)
$taskStyle=[System.Windows.Forms.Control].GetMethod('GetStyle',$taskFlags)
if(-not $taskStyle.Invoke($taskPanel,@([System.Windows.Forms.ControlStyles]::OptimizedDoubleBuffer))){throw 'Conductor panel is not buffered'}
$taskForm.Opacity=0
$taskForm.ShowInTaskbar=$false
$taskForm.Show()
$taskTabs.SelectedIndex=1
$taskExpanded.Checked=$true
$taskEngine.GetMethod('pc_set').Invoke($null,@($taskEngine.GetMethod('pc_global_id').Invoke($null,@(0)),160)) | Out-Null
$taskEngine.GetMethod('pc_master').Invoke($null,@(0)) | Out-Null
$taskEngine.GetMethod('pc_play').Invoke($null,@(1)) | Out-Null
[System.Windows.Forms.Application]::DoEvents()
$script:pcInvalidations=0
$taskPanel.add_Invalidated({$script:pcInvalidations++})
$taskBuffer=New-Object single[] 8820
$taskWatch=[Diagnostics.Stopwatch]::StartNew()
for($taskStep=0;$taskStep -lt 60;$taskStep++){
 [PcDllPath]::Render($taskBuffer,4410)
 do{[System.Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 5}while($taskWatch.ElapsedMilliseconds -lt ($taskStep+1)*100)
}
if($script:pcInvalidations -gt 6){throw "Too many conductor redraws: $script:pcInvalidations"}
$taskTabs.SelectedIndex=0
[System.Windows.Forms.Application]::DoEvents()
$taskPrior=$script:pcInvalidations
for($taskStep=0;$taskStep -lt 12;$taskStep++){
 [PcDllPath]::Render($taskBuffer,4410)
 [System.Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 100
}
if($script:pcInvalidations -ne $taskPrior){throw 'Hidden conductor still redrawing'}
$taskTabs.SelectedIndex=3
[System.Windows.Forms.Application]::DoEvents()
$taskTree=$taskFormType.GetField('toolTree',$taskFlags).GetValue($taskForm)
$taskSeen=New-Object 'System.Collections.Generic.HashSet[int]'
foreach($taskNode in $taskTree.Nodes){
 $taskTree.SelectedNode=$taskNode
 foreach($taskLeaf in $taskNode.Nodes){if($taskLeaf.Tag -is [int]){$taskSeen.Add([int]$taskLeaf.Tag) | Out-Null}}
 [System.Windows.Forms.Application]::DoEvents()
}
if($taskSeen.Count -ne 141){throw "Missing tool parameters: $($taskSeen.Count)"}
$taskPattern=$taskTree.Nodes | Where-Object {$_.Text -eq 'Pattern lanes'}
$taskTree.SelectedNode=$taskPattern
[System.Windows.Forms.Application]::DoEvents()
$taskEditor=$taskFormType.GetField('toolEditor',$taskFlags).GetValue($taskForm)
$taskBits=$taskEditor.GetControlFromPosition(1,0)
$taskParam=$taskPattern.Nodes[0].Tag
$taskBefore=[int]$taskEngine.GetMethod('pc_get').Invoke($null,@($taskParam))
$taskBits.Controls[15].Checked=-not $taskBits.Controls[15].Checked
$taskAfter=[int]$taskEngine.GetMethod('pc_get').Invoke($null,@($taskParam))
if(($taskBefore -bxor $taskAfter) -band 65535 -ne 32768){throw '16th lane checkbox did not change the signed mask'}
$taskTree.SelectedNode=$taskTree.Nodes[0]
$taskTabs.SelectedIndex=4
[System.Windows.Forms.Application]::DoEvents()
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition 'using System;using System.Reflection;using System.Windows.Forms;public static class ToolPressProbe{public static Control Find(Control root,string text){foreach(Control c in root.Controls){if(c is Button&&c.Text==text)return c;Control child=Find(c,text);if(child!=null)return child;}return null;}public static void Press(Control c){typeof(Control).GetMethod("OnMouseDown",BindingFlags.Instance|BindingFlags.NonPublic).Invoke(c,new object[]{new MouseEventArgs(MouseButtons.Left,1,5,5,0)});}}'
$taskButton=[ToolPressProbe]::Find($taskForm,'Repeat')
[ToolPressProbe]::Press($taskButton)
if([int]$taskEngine.GetMethod('pc_tool_state').Invoke($null,@(3)) -ne 1){throw 'Effect press not routed'}
$taskFormType.GetMethod('ReleaseHeldTools',$taskFlags).Invoke($taskForm,@()) | Out-Null
if([int]$taskEngine.GetMethod('pc_tool_state').Invoke($null,@(3)) -ne 0){throw 'Effect did not release'}
"PASS: all 141 controls reachable; pattern bit 16 toggles; held effect routes and releases."
# Inject decoded MIDI without opening a physical controller port.
if($OfflineAudio){
 # Synthetic routing only: a hosted runner may have no audio endpoint. Do not
 # enter StartAudio's user-facing device-error dialog during packet injection.
 $taskFormType.GetField('audio',$taskFlags).SetValue($taskForm,$true)
}
$taskTabs.SelectedIndex=5
[System.Windows.Forms.Application]::DoEvents()
$taskMidi=$taskFormType.GetField('midiRouter',$taskFlags).GetValue($taskForm)
$taskBackground=$taskFormType.GetField('midiBackground',$taskFlags).GetValue($taskForm)
Add-Type -ReferencedAssemblies System.Windows.Forms -TypeDefinition 'using System;using System.Reflection;public static class MidiUiProbe{public static void Packet(object router,uint raw){router.GetType().GetMethod("Packet").Invoke(router,new object[]{raw});}public static int Active(object router){return (int)router.GetType().GetProperty("ActiveNote").GetValue(router,null);}}'
$taskEngine.GetMethod('pc_master').Invoke($null,@(0)) | Out-Null
$taskBackground.Checked=$true
[MidiUiProbe]::Packet($taskMidi,[uint32](0x90 -bor (60 -shl 8) -bor (100 -shl 16)))
$taskFormType.GetMethod('MidiDeactivate',$taskFlags).Invoke($taskForm,@()) | Out-Null
if([MidiUiProbe]::Active($taskMidi) -ne 60){throw 'Background MIDI lost held note'}
$taskBackground.Checked=$false
if([MidiUiProbe]::Active($taskMidi) -ne -1){throw 'Focus release failed'}
$taskFormType.GetField('midiAppActive',$taskFlags).SetValue($taskForm,$true)
$taskFormType.GetField('dirty',$taskFlags).SetValue($taskForm,$false)
$taskFormType.GetField('midiLearnTarget',$taskFlags).SetValue($taskForm,0)
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,21,97)) | Out-Null
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,21,127)) | Out-Null
if([int]$taskEngine.GetMethod('pc_macro_get').Invoke($null,@(0)) -ne 50){throw 'MIDI macro learn not applied'}
if($taskFormType.GetField('dirty',$taskFlags).GetValue($taskForm)){throw 'Temporary MIDI macro dirtied the project'}
$taskTargetBox=$taskFormType.GetField('midiTarget',$taskFlags).GetValue($taskForm)
if($taskTargetBox.SelectedIndex -ne 1){throw 'MIDI Learn did not advance to the next target'}
$taskFormType.GetField('midiLearnTarget',$taskFlags).SetValue($taskForm,$taskTargetBox.SelectedIndex)
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,30,34)) | Out-Null
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,30,64)) | Out-Null
$taskBindings=$taskFormType.GetField('midiBindings',$taskFlags).GetValue($taskForm)
if($taskBindings.Find(0,21) -ne 0 -or $taskBindings.Find(0,30) -ne 1){throw 'Second learned knob overwrote the first target'}
$taskFormType.GetField('midiLearnTarget',$taskFlags).SetValue($taskForm,6)
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,22,34)) | Out-Null
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,22,64)) | Out-Null
$taskLeadParam=[int]$taskEngine.GetMethod('pc_track_param').Invoke($null,@(2,0))
if([int]$taskEngine.GetMethod('pc_get').Invoke($null,@($taskLeadParam)) -ne 50){throw 'MIDI level learn not applied'}
if(-not $taskFormType.GetField('dirty',$taskFlags).GetValue($taskForm)){throw 'MIDI mix edit not marked for save'}
[MidiUiProbe]::Packet($taskMidi,[uint32](0x90 -bor (60 -shl 8) -bor (100 -shl 16)))
$taskFormType.GetField('midiTopology',$taskFlags).SetValue($taskForm,$true)
[System.Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 100;[System.Windows.Forms.Application]::DoEvents()
if([MidiUiProbe]::Active($taskMidi) -ne -1){throw 'Device-change event did not release keyboard'}
$taskEngine.GetMethod('pc_audio_stop').Invoke($null,@()) | Out-Null
$taskFormType.GetField('audio',$taskFlags).SetValue($taskForm,$false)
$taskFormType.GetField('midiLearnTarget',$taskFlags).SetValue($taskForm,11)
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,23,97)) | Out-Null
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,23,127)) | Out-Null
if([int]$taskEngine.GetMethod('pc_master_get').Invoke($null,@()) -ne 4096){throw 'Master CC mapping not applied'}
$taskEngine.GetMethod('pc_master').Invoke($null,@(0)) | Out-Null
$taskFormType.GetField('midiLearnTarget',$taskFlags).SetValue($taskForm,14)
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,24,97)) | Out-Null
$taskFormType.GetMethod('MidiControl',$taskFlags).Invoke($taskForm,@(0,24,127)) | Out-Null
if([int]$taskEngine.GetMethod('pc_direction_get').Invoke($null,@(4)) -ne 100){throw 'Development CC mapping not applied'}
"PASS: MIDI UI learn, macro/mix/master/conductor mapping, background hold, focus and device-change release."
$taskEngine.GetMethod('pc_panic').Invoke($null,@()) | Out-Null
$taskFormType.GetField('dirty',$taskFlags).SetValue($taskForm,$false)
$taskForm.Close();$taskForm.Dispose()
"PASS: buffered live form; $taskPrior conductor invalidations over six seconds of playback; no hidden-panel invalidations."




