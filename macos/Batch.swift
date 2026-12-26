import Foundation
import Darwin

enum Destination: String, CaseIterable {
    case original = "原目录", subfolder = "在原目录下新建文件夹", chosen = "其他位置"
}

struct Settings: Equatable {
    var png = false
    var quality = 100
    var location = Destination.subfolder
    var name = "cqdsraw"
    var other: URL?
    var ext: String { png ? "png" : "jpg" }
    var folderName: String { name.trimmingCharacters(in: .whitespacesAndNewlines) }
    var issue: String? {
        switch location {
        case .subfolder:
            if folderName.isEmpty || folderName.hasPrefix(".") || folderName.contains("/") || folderName.contains(":") || folderName.utf8.count > 255 { return "请输入有效的文件夹名称" }
        case .chosen:
            if other == nil { return "请先选择导出文件夹" }
        default: break
        }
        return nil
    }
    func folder(of input: URL) throws -> URL {
        if let issue { throw Issue(issue) }
        let parent = input.deletingLastPathComponent()
        switch location {
        case .original: return parent
        case .subfolder:
            let dir = parent.appendingPathComponent(folderName, isDirectory: true)
            if (try? dir.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink) == true {
                throw Issue("同名文件夹是链接，请更换名称")
            }
            try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
            return dir
        case .chosen:
            guard let other else { throw Issue("请选择导出位置") }
            return other
        }
    }
}

struct Issue: LocalizedError {
    var errorDescription: String?
    init(_ message: String) { errorDescription = message }
}

struct Photo: Identifiable {
    let url: URL
    let bytes: Int64
    var id: URL { url }
    var size: String { ByteCountFormatter.string(fromByteCount: bytes, countStyle: .file) }
}

enum Batch {
    static let types: Set<String> = ["arw","sr2","srf","cr2","cr3","crw","nef","nrw","rw2","raw","raf","dng"]
    static func scan(_ files: [URL], excluding: Set<URL>) -> ([Photo],Int) {
        let fm = FileManager.default
        var seen = excluding
        var items = [Photo]()
        var errors = 0
        func include(_ file: URL) {
            guard types.contains(file.pathExtension.lowercased()) else { return }
            let u = file.standardizedFileURL.resolvingSymlinksInPath()
            guard seen.insert(u).inserted else { return }
            guard let info = try? u.resourceValues(forKeys: [.isRegularFileKey,.fileSizeKey]), info.isRegularFile == true,
                  fm.isReadableFile(atPath:u.path) else { errors += 1; return }
            items.append(Photo(url: u, bytes: Int64(info.fileSize ?? 0)))
        }
        for file in files where file.isFileURL {
            var folder: ObjCBool = false
            guard fm.fileExists(atPath:file.path,isDirectory:&folder) else { errors += 1; continue }
            if folder.boolValue {
                if let entries = fm.enumerator(at:file,includingPropertiesForKeys:[.isRegularFileKey,.fileSizeKey],
                                options:[.skipsHiddenFiles,.skipsPackageDescendants],
                                errorHandler: { _,_ in errors += 1; return true }) {
                    for case let entry as URL in entries { include(entry) }
                } else { errors += 1 }
            } else { include(file) }
        }
        return (items.sorted { $0.url.path.localizedStandardCompare($1.url.path) == .orderedAscending },errors)
    }

    static func convert(_ input: URL, _ settings: Settings, engine: URL,
                        cancelled: @escaping () -> Bool) throws -> URL {
        let fm = FileManager.default
        guard fm.isReadableFile(atPath: input.path) else { throw Issue("找不到原片，或没有读取权限") }
        let folder = try settings.folder(of: input)
        guard fm.isWritableFile(atPath:folder.path) else { throw Issue("目录不可写，请改选其他位置") }
        let temp = folder.appendingPathComponent(".cqdsraw-\(UUID().uuidString).\(settings.ext)")
        defer { try? fm.removeItem(at:temp) }
        for retry in [false,true] {
            if cancelled() { throw CancellationError() }
            let tool = Process()
            tool.executableURL = engine
            tool.arguments = [input.path,temp.path,settings.ext,String(settings.quality)] + (retry ? ["libraw"] : [])
            tool.standardOutput = FileHandle.nullDevice
            tool.standardError = FileHandle.nullDevice
            try tool.run()
            while tool.isRunning {
                if cancelled() {
                    tool.terminate()
                    tool.waitUntilExit()
                    throw CancellationError()
                }
                Thread.sleep(forTimeInterval:0.08)
            }
            if cancelled() { throw CancellationError() }
            if tool.terminationReason == .uncaughtSignal && !retry {
                try? fm.removeItem(at:temp)
                continue
            }
            switch tool.terminationStatus {
            case 0: break
            case 3: throw Issue("写入失败，请检查权限及磁盘空间")
            default: throw Issue("无法解码，请检查原片或机型支持")
            }
            break
        }
        guard (try temp.resourceValues(forKeys:[.fileSizeKey]).fileSize ?? 0) > 0 else { throw Issue("导出文件为空") }
        let base = input.deletingPathExtension().lastPathComponent
        var number = 0
        while !cancelled() {
            let filename = base + (number == 0 ? "" : "_\(number)") + "." + settings.ext
            let target = folder.appendingPathComponent(filename)
            // Exclusive rename keeps concurrent exports from replacing an existing file.
            if renamex_np(temp.path, target.path, UInt32(RENAME_EXCL)) == 0 { return target }
            let code = errno
            if code == EEXIST { number += 1; continue }
            if code == ENOTSUP || code == EINVAL || code == ENOSYS {
                do {
                    try fm.copyItem(at: temp, to: target)
                    return target
                } catch let error as CocoaError where error.code == .fileWriteFileExists {
                    number += 1; continue
                }
            }
            throw NSError(domain: NSPOSIXErrorDomain,code:Int(code))
        }
        throw CancellationError()
    }
}
