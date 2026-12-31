// name: Moon
// permissions: clipboard, windows, system
// SOON is put in by summon.ps1. No file on any drive is called zqblood: Enter must never open a real one.
print("read " + load("runs", 0));
command("Zqblood moon", || { save("runs", load("runs", 0) + 1); print("chosen " + load("runs", 0)); });
command("Broken moon", || { throw "oops"; });
hotkey("Ctrl+Alt+Shift+F24", || print("pressed"));
every(1, || print("tick"));
at("SOON", || print("on time"));
let n = 0;
widget("w", 1, || { n += 1; "  Moon " + n });
widget("d", 60, || #{ draw: [#{ graph: [1, 2.5, 200] }, "34 %", #{ battery: 71.6, charging: true }, #{ icon: " Sun" }, #{ ring: -1 }, (), #{ meter: "x" }] });
widget("bad", 60, || nonsense());
on("search_opened", || print("opened"));
on("search_closed", || print("closed"));
on("window_opened", |w| print("window " + w.title + " of " + w.app));
on("clipboard", |t| print("copied " + t));
search(|q| if q == "zqblood" { [#{ title: "Row one", subtitle: "under it", copy: "xyz" }, #{ title: "no", open: "C:\\Windows\\notepad.exe" }, "plain row", ()] });
