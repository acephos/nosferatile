// Hands out the files of a folder on this PC alone, so that a store can be tried without the web.
using System; using System.IO; using System.Net; using System.Net.Sockets; using System.Text; using System.Threading;
public static class Stall {
    public static volatile string Root; public static volatile int Delay; public static readonly System.Collections.Concurrent.ConcurrentQueue<string> Asked = new System.Collections.Concurrent.ConcurrentQueue<string>();
    public static void Open(int port, string root) {
        Root = root; var l = new TcpListener(IPAddress.Loopback, port); l.Start(100);
        var t = new Thread(() => { while (true) { var c = l.AcceptTcpClient(); ThreadPool.QueueUserWorkItem(_ => { try { Serve(c); } catch (Exception) { } finally { c.Close(); } }); } }); t.IsBackground = true; t.Start();
    }
    static void Serve(TcpClient c) {
        var s = c.GetStream(); var r = new StreamReader(s); string first = r.ReadLine(), h; while (!string.IsNullOrEmpty(h = r.ReadLine())) { }
        string path = Uri.UnescapeDataString(first.Split(' ')[1]).TrimStart('/'); Asked.Enqueue(path); if (Delay > 0) Thread.Sleep(Delay);
        string file = Path.Combine(Root, path.Replace('/', '\\')); bool there = !path.Contains("..") && File.Exists(file); byte[] b = there ? File.ReadAllBytes(file) : new byte[0];
        var head = Encoding.ASCII.GetBytes("HTTP/1.1 " + (there ? "200 OK" : "404 Not Found") + "\r\nContent-Length: " + b.Length + "\r\nConnection: close\r\n\r\n"); s.Write(head, 0, head.Length); s.Write(b, 0, b.Length); s.Flush();
    }
}