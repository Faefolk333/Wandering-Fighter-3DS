using Nebula;
using Nebula.Core.FileReaders;
using Nebula.Core.Memory;
using Newtonsoft.Json;
using System.Drawing.Imaging;

if (args.Length < 2 || args.Length > 3) throw new ArgumentException("Usage: Extractor input.exe output-directory [all|events|scene-handles|fonts|frame-headers]");
if (args.Length==3 && args[2]!="all" && args[2]!="events" && args[2]!="scene-handles" && args[2]!="fonts" && args[2]!="frame-headers") throw new ArgumentException("Unknown export mode");
bool all = args.Length==3 && args[2]=="all";
string input = Path.GetFullPath(args[0]);
string output = Path.GetFullPath(args[1]);
Directory.CreateDirectory(output);
// Some upstream readers reopen their path with read/write access. Never give
// those readers the owner's original path. This uniquely owned, writable
// snapshot is retained with the private extraction output for diagnosis.
string snapshotDirectory = Path.Combine(output, ".source-input-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(snapshotDirectory);
string snapshot = Path.Combine(snapshotDirectory, "source-game.exe");
using (var original = File.OpenRead(input))
using (var destination = File.Create(snapshot)) original.CopyTo(destination);
input = snapshot;
Directory.SetCurrentDirectory(AppContext.BaseDirectory);
NebulaCore.Init();
NebulaCore.FilePath = input;
NebulaCore.CurrentReader = new EXEFileReader();
using var inputStream = new FileStream(input, FileMode.Open, FileAccess.Read, FileShare.Read);
using var reader = new ByteReader(inputStream);
NebulaCore.CurrentReader.LoadGame(reader, input);
var game = NebulaCore.PackageData;
if (all || (args.Length==3 && args[2]=="frame-headers")) {
    File.WriteAllText(Path.Combine(output,"frame-headers.json"),JsonConvert.SerializeObject(game.Frames.Select((f,i)=>new {index=i,f.FrameHeader.Width,f.FrameHeader.Height,background=new[]{(int)f.FrameHeader.Background.R,(int)f.FrameHeader.Background.G,(int)f.FrameHeader.Background.B},flags=f.FrameHeader.FrameFlags.Value})));
    Console.WriteLine("Frame header metadata export complete: "+game.Frames.Count);
    if (!all) return;
}
if (all || (args.Length==3 && args[2]=="fonts")) {
    File.WriteAllText(Path.Combine(output,"fonts.json"),JsonConvert.SerializeObject(game.FontBank.Fonts.Values.Select(f=>new {f.Handle,f.Name,f.Height,f.Width,f.Weight,f.Italic,f.Underline,f.StrikeOut,f.CharSet,f.Quality,f.PitchAndFamily})));
    Console.WriteLine("Font metadata export complete: "+game.FontBank.Fonts.Count);
    if (!all) return;
}
if (all || (args.Length==3 && args[2]=="scene-handles")) {
    File.WriteAllText(Path.Combine(output,"scene-handles.json"),JsonConvert.SerializeObject(new {
        source="Original EXE FrameHandles chunk 0x222B; handle table indexes map to runtime frame indexes",
        handles=game.FrameHandles,
        frames=game.Frames.Select((f,i)=>new {index=i,name=f.FrameName,declaredHandle=f.Handle})
    }));
    Console.WriteLine("Scene handle export complete: "+game.FrameHandles.Count+" handles, "+game.Frames.Count+" frames");
    if (!all) return;
}
if (all || (args.Length==3 && args[2]=="events")) {
    File.WriteAllText(Path.Combine(output,"sprite-points.json"),JsonConvert.SerializeObject(
        game.ImageBank.Images.Values.Select(i=>new {i.Handle,i.HotspotX,i.HotspotY,i.ActionPointX,i.ActionPointY})));
    var irSettings=new JsonSerializerSettings { ContractResolver=new FieldsOnlyResolver(),ReferenceLoopHandling=ReferenceLoopHandling.Error };
    object instruction(Nebula.Core.Data.Chunks.FrameChunks.Events.ACEventBase instruction) => new {
        type=instruction.ObjectType,code=instruction.Num,objectId=instruction.ObjectInfo,
        objectList=instruction.ObjectInfoList,flags=instruction.EventFlags.Value,
        otherFlags=instruction.OtherFlags.Value,
        parameters=instruction.Parameters.Select(p=>new {code=p.Code,kind=p.Data.GetType().Name,
            data=Newtonsoft.Json.Linq.JToken.Parse(JsonConvert.SerializeObject(p.Data,irSettings))})
    };
    for(int index=0;index<game.Frames.Count;index++) {
        var frame=game.Frames[index];
        using var text=all ? new StreamWriter(Stream.Null) : new StreamWriter(Path.Combine(output,$"events-{index:D2}.txt"));
        text.WriteLine(frame.FrameName);
        for(int n=0;!all && n<frame.FrameEvents.Events.Count;n++) {
            var evt=frame.FrameEvents.Events[n];
            text.WriteLine($"\nEVENT {n} flags={evt.EventFlags.Value}");
            foreach(var c in evt.Conditions) {try {text.WriteLine("IF "+c.ToString());}catch(Exception e){text.WriteLine("IF [decode error] "+e.Message);}}
            foreach(var a in evt.Actions) {try {text.WriteLine("DO "+a.ToString());}catch(Exception e){text.WriteLine("DO [decode error] "+e.Message);}}
        }
        File.WriteAllText(Path.Combine(output,$"ir-{index:D2}.json"),JsonConvert.SerializeObject(new {
            index,name=frame.FrameName,width=frame.FrameHeader.Width,height=frame.FrameHeader.Height,
            events=frame.FrameEvents.Events.Select((e,n)=>new {index=n,flags=e.EventFlags.Value,
                conditions=e.Conditions.Select(instruction),actions=e.Actions.Select(instruction)})
        }));
    }
    Console.WriteLine("Readable event export complete");
    if (!all) return;
}
Directory.CreateDirectory(Path.Combine(output, "images"));
Directory.CreateDirectory(Path.Combine(output, "raw-images"));
var rawMetadata = game.ImageBank.Images.Values.Select(i => new { i.Handle,i.Width,i.Height,i.HotspotX,i.HotspotY,i.GraphicMode,Flags=i.Flags.Value,Transparent=i.TransparentColor.ToArgb(),Size=i.ImageData.Length }).ToArray();
File.WriteAllText(Path.Combine(output,"raw-images.json"),JsonConvert.SerializeObject(rawMetadata));
int good = 0;
var errors = new List<string>();
foreach (var img in game.ImageBank.Images.Values) {
    File.WriteAllBytes(Path.Combine(output,"raw-images",img.Handle+".bin"),img.ImageData);
    // The converter's MMF decoder handles every original image. Avoid a
    // redundant generic GDI pass (and its known unsupported-image failures).
    if (all) continue;
    try { img.GetBitmap().Save(Path.Combine(output, "images", img.Handle + ".png"), ImageFormat.Png); img.DisposeBmp(); good++; }
    catch(Exception e) { errors.Add($"Image {img.Handle}: {e.Message}"); }
}
var settings = new JsonSerializerSettings { ReferenceLoopHandling = ReferenceLoopHandling.Ignore, Formatting = Formatting.None, ContractResolver = new FieldsOnlyResolver(), PreserveReferencesHandling = PreserveReferencesHandling.Objects };
File.WriteAllText(Path.Combine(output, "summary.json"), JsonConvert.SerializeObject(new { game.AppName, game.Author, game.ProductBuild, Engine = NebulaCore.GameType(), game.AppHeader, ImageCount = game.ImageBank.Images.Count, ExportedImages = good, errors, Frames = game.Frames.Select(f => new { f.FrameName, f.FrameHeader }), game.Extensions }, settings));
if (!File.Exists(Path.Combine(output,"frames.json"))) File.WriteAllText(Path.Combine(output, "frames.json"), JsonConvert.SerializeObject(game.Frames, settings));
File.WriteAllText(Path.Combine(output, "objects.json"), JsonConvert.SerializeObject(game.FrameItems, settings));
File.WriteAllText(Path.Combine(output, "scenes.json"), JsonConvert.SerializeObject(game.Frames.Select((f,i) => new { index=i, name=f.FrameName, width=f.FrameHeader.Width, height=f.FrameHeader.Height, instances=f.FrameInstances.Instances, events=f.FrameEvents.Events.Count }), settings));
File.WriteAllText(Path.Combine(output, "images.json"), JsonConvert.SerializeObject(game.ImageBank.Images.Values.Select(i => new { i.Handle, i.Width, i.Height, i.HotspotX, i.HotspotY }), settings));
Directory.CreateDirectory(Path.Combine(output, "audio"));
foreach(var s in game.SoundBank.Sounds.Values) File.WriteAllBytes(Path.Combine(output,"audio", "sound-"+s.Handle+".bin"),s.Data);
foreach(var m in game.MusicBank.Music.Values) File.WriteAllBytes(Path.Combine(output,"audio", "music-"+m.Handle+".bin"),m.Data);
Console.WriteLine($"EXTRACTED: {game.AppName}; {good} images; {game.Frames.Count} frames; {errors.Count} image errors");

class FieldsOnlyResolver : Newtonsoft.Json.Serialization.DefaultContractResolver {
    protected override IList<Newtonsoft.Json.Serialization.JsonProperty> CreateProperties(Type type, MemberSerialization mode) {
        return base.CreateProperties(type, mode).Where(p => p.PropertyName != "Parent" && p.PropertyName != "BitmapCache" && p.PropertyName != "ChunkData" && p.PropertyName != "FrameEvents").ToList();
    }
}
