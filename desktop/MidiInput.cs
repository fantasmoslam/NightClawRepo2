// SPDX-License-Identifier: GPL-3.0-only
using System;using System.Collections.Generic;using System.Runtime.InteropServices;using System.Text;
// The WinMM callback only copies short packets. Driver calls and synthesis stay
// outside the callback, avoiding stop/reset/close callback deadlocks.
sealed class MidiInput : IDisposable {
 // WinMM exposes no serial number, so a port is identified by name, maker/product ids
 // and its position among identical devices. Ids can shift when devices are replugged.
 public sealed class Port {public int Id;public string Name;public ushort Mid,Pid;public string Key="";public override string ToString(){return (Id+1)+" - "+Name;}}
 [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)] struct Caps {public ushort Mid,Pid;public uint Version;[MarshalAs(UnmanagedType.ByValTStr,SizeConst=32)] public string Name;public uint Support;}
 delegate void Callback(IntPtr handle,uint message,UIntPtr instance,UIntPtr data,UIntPtr stamp);
 [DllImport("winmm.dll")] static extern uint midiInGetNumDevs();
 [DllImport("winmm.dll",CharSet=CharSet.Unicode)] static extern uint midiInGetDevCapsW(UIntPtr id,out Caps caps,uint size);
 [DllImport("winmm.dll")] static extern uint midiInOpen(out IntPtr handle,uint id,Callback callback,UIntPtr instance,uint flags);
 [DllImport("winmm.dll")] static extern uint midiInStart(IntPtr handle);
 [DllImport("winmm.dll")] static extern uint midiInStop(IntPtr handle);
 [DllImport("winmm.dll")] static extern uint midiInReset(IntPtr handle);
 [DllImport("winmm.dll")] static extern uint midiInClose(IntPtr handle);
 [DllImport("winmm.dll",CharSet=CharSet.Unicode)] static extern uint midiInGetErrorTextW(uint error,StringBuilder text,uint length);
 // Driver calls go through these fields so tests can simulate driver failures.
 internal static Func<IntPtr,uint> StopDriver=midiInStop,ResetDriver=midiInReset,CloseDriver=midiInClose;
 // Inputs whose handle Windows refused to close: the driver may still call back, so
 // the instance and its callback delegate stay alive for the life of the process.
 static readonly List<MidiInput> stranded=new List<MidiInput>();
 internal static int StrandedCount{get{lock(stranded)return stranded.Count;}}
 readonly object gate=new object();readonly Queue<uint> packets=new Queue<uint>();readonly Callback callback;
 readonly Action signal;IntPtr handle;volatile bool accepting;string fault;bool signalled;
 public bool Connected{get{return handle!=IntPtr.Zero;}}
 public MidiInput(Action signal){this.signal=signal;callback=Receive;}
 public static List<Port> Ports(){var ports=new List<Port>();uint n=midiInGetNumDevs();for(uint i=0;i<n;i++){Caps c;if(midiInGetDevCapsW((UIntPtr)i,out c,(uint)Marshal.SizeOf(typeof(Caps)))==0)ports.Add(new Port{Id=(int)i,Name=c.Name,Mid=c.Mid,Pid=c.Pid});}AssignKeys(ports);return ports;}
 public static void AssignKeys(List<Port> ports){var seen=new Dictionary<string,int>();foreach(var p in ports){string b=(p.Name??"")+"|"+p.Mid.ToString("X4")+":"+p.Pid.ToString("X4");int k;seen.TryGetValue(b,out k);seen[b]=k+1;p.Key=b+"#"+k;}}
 public static string Signature(List<Port> ports){var b=new StringBuilder();foreach(var p in ports)b.Append(p.Id).Append(':').Append(p.Key).Append('\n');return b.ToString();}
 static string Error(uint code){var b=new StringBuilder(256);midiInGetErrorTextW(code,b,256);return b.Length>0?b.ToString():"Windows MIDI error "+code;}
 public void Open(int id){Close();uint r=midiInOpen(out handle,(uint)id,callback,UIntPtr.Zero,0x30000);if(r!=0){handle=IntPtr.Zero;throw new InvalidOperationException(Error(r));}accepting=true;r=midiInStart(handle);if(r!=0){Close();throw new InvalidOperationException(Error(r));}}
 void Receive(IntPtr source,uint message,UIntPtr instance,UIntPtr data,UIntPtr stamp){
  if(!accepting)return;bool wake=false;
  try{lock(gate){if(!accepting)return;
   if(message==0x3c3||message==0x3cc){if(packets.Count>=2048){packets.Clear();fault="MIDI input overflow. Notes released; reconnect the controller.";}else packets.Enqueue((uint)data.ToUInt64());}
   else if(message==0x3c5)fault="The MIDI driver reported invalid data. Notes released.";
   else return;
   if(!signalled){signalled=true;wake=true;}
  }if(wake&&signal!=null)signal();}catch(Exception){lock(gate){fault="MIDI callback failed. Notes released.";}}
 }
 public uint[] Drain(out string error){lock(gate){int n=Math.Min(128,packets.Count);var result=new uint[n];for(int i=0;i<n;i++)result[i]=packets.Dequeue();error=fault;fault=null;signalled=packets.Count>0;return result;}}
 public void Clear(){lock(gate){packets.Clear();fault=null;signalled=false;}}
 // Returns null on success, or a message when Windows would not release the device.
 public string Close(){accepting=false;IntPtr old=handle;handle=IntPtr.Zero;string error=null;
  if(old!=IntPtr.Zero){StopDriver(old);ResetDriver(old);uint r=CloseDriver(old);
   if(r!=0){ResetDriver(old);r=CloseDriver(old);}
   if(r!=0){lock(stranded)if(!stranded.Contains(this))stranded.Add(this);error="Windows did not release the MIDI input ("+Error(r)+"). Notes released; restart NightClaw before using this device again.";}}
  Clear();GC.KeepAlive(callback);return error;}
 public void Dispose(){Close();}
}
