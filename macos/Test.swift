import Foundation
import ImageIO
@main struct Checks {
    static func main() throws {
        let root = URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
        let engine = URL(fileURLWithPath:CommandLine.arguments[2])
        let fm = FileManager.default
        let temp = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? fm.removeItem(at:temp) }
        let nested = temp.appendingPathComponent("二级 目录")
        try fm.createDirectory(at:nested,withIntermediateDirectories:true)
        let input = nested.appendingPathComponent("照片.CR2")
        try fm.copyItem(at:root.appendingPathComponent("Canon.CR2"),to:input)
        let dummy = nested.appendingPathComponent("照片.jpg")
        try Data("original".utf8).write(to:dummy)
        let (items,errors) = Batch.scan([temp,nested,input],excluding:[])
        precondition(items.count == 1 && errors == 0)
        var s = Settings()
        precondition(s.quality == 100)
        func export(_ u: URL) throws -> URL { try Batch.convert(u,s,engine:engine,cancelled:{false}) }
        let sub = try export(input)
        precondition(sub.deletingLastPathComponent().lastPathComponent == s.name)
        s.location = .original
        s.quality = 0
        let next = try export(input)
        precondition(next.lastPathComponent == "照片_1.jpg")
        let check = try Data(contentsOf:dummy)
        precondition(check == Data("original".utf8))
        s.location = .chosen; s.other = temp
        s.png = true
        let png = try export(input)
        precondition(png.lastPathComponent == "照片.png")
        let src = CGImageSourceCreateWithURL(png as CFURL,nil)!
        let cg = CGImageSourceCreateImageAtIndex(src,0,nil)!
        precondition(cg.bitsPerComponent == 16 && cg.width == 2592)
        let bad = temp.appendingPathComponent("bad.NEF")
        try Data("bad".utf8).write(to:bad)
        do { _ = try export(bad); fatalError() } catch { print(error.localizedDescription) }
        let begin = Date()
        do {
            _ = try Batch.convert(input,s,engine:engine,cancelled:{Date().timeIntervalSince(begin)>0.12})
            fatalError()
        } catch is CancellationError {}
        let contents = try fm.contentsOfDirectory(atPath:temp.path)
        precondition(!contents.contains(where:{$0.hasPrefix(".cqdsraw")}))
        print("PASS: recursive import, duplicates, destinations, collisions, 16-bit, failure, cancel")
    }
}
