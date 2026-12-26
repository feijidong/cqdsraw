import SwiftUI
import UniformTypeIdentifiers
import ImageIO

enum StateOfPhoto {
    case waiting, exporting, done(URL), failed(String)
    var failed: Bool { if case .failed = self { return true }; return false }
    var pending: Bool { if case .waiting = self { return true }; return false }
}
final class Row: ObservableObject, Identifiable {
    let photo: Photo
    var id: URL { photo.url }
    @Published var status = StateOfPhoto.waiting
    init(_ photo: Photo) { self.photo = photo }
}
final class Stop: @unchecked Sendable {
    private let lock = NSLock()
    private var stopped = false
    var isSet: Bool { lock.lock(); defer { lock.unlock() }; return stopped }
    func set() { lock.lock(); stopped = true; lock.unlock() }
}

@MainActor
final class QueueModel: ObservableObject {
    @Published var rows = [Row]()
    @Published var settings = Settings()
    @Published var automatic = false
    @Published var importing = false
    @Published var running = false
    @Published var stopping = false
    @Published var message = ""
    @Published var completed = 0
    @Published var total = 0
    @Published var failures = 0
    @Published var showHelp = false
    @Published var lastOutput: URL?
    var stop = Stop()
    var busy: Bool { importing || running }
    var canExport: Bool { !busy && !rows.isEmpty && settings.issue == nil }
    var size: String { ByteCountFormatter.string(fromByteCount:rows.reduce(0){$0+$1.photo.bytes},countStyle:.file) }
    func pick(_ folder: Bool) {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = folder
        panel.canChooseFiles = !folder
        panel.allowsMultipleSelection = true
        panel.prompt = "添加"
        panel.message = folder ? "自动扫描所选文件夹及其子文件夹中的 RAW 照片" : "选择一张或多张 RAW 照片"
        if !folder { panel.allowedContentTypes = Batch.types.compactMap { UTType(filenameExtension:$0) } + [.rawImage] }
        if panel.runModal() == .OK { add(panel.urls) }
    }
    func destination() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.directoryURL = settings.other
        panel.prompt = "选择"
        if panel.runModal() == .OK { settings.other = panel.url; settings.location = .chosen }
    }
    func add(_ urls: [URL]) {
        guard !busy else { return }
        importing = true
        message = ""
        let existing = Set(rows.map(\.id))
        Task {
            let (photos, errors) = await Task.detached(priority:.userInitiated) {
                Batch.scan(urls,excluding:existing)
            }.value
            let incoming = photos.map(Row.init)
            rows += incoming
            importing = false
            if errors > 0 { message = "有 \(errors) 个项目无法读取，请检查访问权限" }
            else if incoming.isEmpty { message = "没有新的 RAW 照片，已跳过重复或不支持的文件" }
            if automatic && !incoming.isEmpty && canExport { start(incoming) }
        }
    }
    func clear() {
        rows.removeAll(); failures = 0; message = ""; lastOutput = nil
    }
    func remove(_ row: Row) {
        rows.removeAll { $0.id == row.id }
        if row.status.failed { failures -= 1 }
        message = ""
        if rows.isEmpty { clear() }
    }
    func cancel() {
        stopping = true
        stop.set()
    }
    func start(_ subset: [Row]? = nil) {
        guard canExport else { return }
        guard let helper = Bundle.main.url(forAuxiliaryExecutable:"convert") else {
            message = "缺少转换组件，请重新安装"; return
        }
        NSApp.keyWindow?.makeFirstResponder(nil)
        let batch = subset ?? rows
        let options = settings
        let flag = Stop()
        stop = flag
        running = true; stopping = false; total = batch.count; completed = 0
        message = ""; lastOutput = nil
        for row in batch { row.status = .waiting }
        failures = rows.filter { $0.status.failed }.count
        let prior = failures
        Task {
            for row in batch {
                if flag.isSet { break }
                row.status = .exporting
                let src = row.id
                do {
                    let out = try await Task.detached(priority:.userInitiated) {
                        try Batch.convert(src,options,engine:helper,cancelled:{flag.isSet})
                    }.value
                    row.status = .done(out)
                    lastOutput = out
                } catch is CancellationError {
                    row.status = .waiting
                    break
                } catch {
                    row.status = .failed(error.localizedDescription)
                    failures += 1
                }
                completed += 1
            }
            let bad = failures-prior
            message = (flag.isSet ? "已停止" : "导出完成") + " · 成功 \(completed-bad) 张" + (bad > 0 ? " · 失败 \(bad) 张" : "")
            running = false; stopping = false
        }
    }
}

enum Thumbnails {
    static let worker: OperationQueue = {
        let q = OperationQueue()
        q.maxConcurrentOperationCount = 2
        q.qualityOfService = .utility
        return q
    }()
    static func load(_ url: URL) async -> CGImage? {
        await withCheckedContinuation { reply in
            worker.addOperation {
                autoreleasepool {
                    let options = [kCGImageSourceThumbnailMaxPixelSize:144,
                                   kCGImageSourceCreateThumbnailWithTransform:true,
                                   kCGImageSourceCreateThumbnailFromImageIfAbsent:true] as CFDictionary
                    let image = CGImageSourceCreateWithURL(url as CFURL,nil).flatMap {
                        CGImageSourceCreateThumbnailAtIndex($0,0,options)
                    }
                    reply.resume(returning:image)
                }
            }
        }
    }
}
