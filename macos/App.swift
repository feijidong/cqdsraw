import SwiftUI

let mint = Color(red:0.38, green:0.9, blue:0.78)
let ink = Color(red:0.04,green:0.15,blue:0.145)
let canvas = Color(red:0.079,green:0.088,blue:0.101)
let panel = Color(red:0.113,green:0.124,blue:0.14)
let field = Color.white.opacity(0.064)
let line = Color.white.opacity(0.09)
let muted = Color(red:0.66,green:0.69,blue:0.735)
let primary = Color(white:0.94)

func artwork(_ name:String) -> Image {
    if let url = Bundle.main.url(forResource:name,withExtension:"png"), let image = NSImage(contentsOf:url) {
        return Image(nsImage:image)
    }
    return Image(systemName:"camera.aperture")
}

struct Press: ButtonStyle {
    var active = false
    var height: CGFloat = 36
    @Environment(\.isEnabled) var enabled
    func makeBody(configuration: Configuration) -> some View {
        configuration.label.font(.system(size:13,weight:.semibold))
            .padding(.horizontal,15).frame(height:height)
            .foregroundStyle(active ? ink : primary)
            .background(active ? mint : Color.white.opacity(0.082),in:RoundedRectangle(cornerRadius:9))
            .overlay(RoundedRectangle(cornerRadius:9).strokeBorder(active ? Color.clear : line))
            .opacity(enabled ? (configuration.isPressed ? 0.7 : 1) : 0.48)
            .contentShape(Rectangle())
    }
}
struct DividerLine: View {
    var body: some View { Rectangle().fill(line).frame(height:1) }
}

@MainActor
final class Lifecycle: NSObject, NSApplicationDelegate {
    weak var queue: QueueModel?
    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        guard let queue, queue.running else { return .terminateNow }
        let prompt = NSAlert()
        prompt.messageText = "正在导出照片，要停止并退出吗？"
        prompt.informativeText = "已导出的文件将保留，未完成的照片可以稍后重新导出。"
        prompt.addButton(withTitle:"继续导出")
        prompt.addButton(withTitle:"停止并退出")
        guard prompt.runModal() == .alertSecondButtonReturn else { return .terminateCancel }
        queue.cancel()
        Task {
            while queue.running { try? await Task.sleep(nanoseconds:100_000_000) }
            sender.reply(toApplicationShouldTerminate:true)
        }
        return .terminateLater
    }
}
@main struct Cqdsraw: App {
    @NSApplicationDelegateAdaptor(Lifecycle.self) private var lifecycle
    @StateObject var model = QueueModel()
    var body: some Scene {
        Window("cqdsraw",id:"main") {
            MainView(m:model)
                .preferredColorScheme(.dark)
                .frame(minWidth:890,minHeight:650)
                .onAppear { lifecycle.queue = model }
                .onOpenURL { model.add([$0]) }
        }
        .windowStyle(.hiddenTitleBar)
        .windowResizability(.contentMinSize)
        .defaultSize(width:1040,height:702)
        .commands {
            CommandGroup(replacing:.newItem) {
                Button("添加照片…") { model.pick(false) }.keyboardShortcut("o").disabled(model.busy)
                Button("添加文件夹…") { model.pick(true) }.keyboardShortcut("o",modifiers:[.command,.shift]).disabled(model.busy)
                Divider()
                Button("开始导出") { model.start() }.keyboardShortcut("e").disabled(!model.canExport)
                Button("停止导出") { model.cancel() }.disabled(!model.running)
            }
            CommandGroup(replacing:.help) {
                Button("cqdsraw 使用说明") { model.showHelp = true }
            }
        }
    }
}

struct MainView: View {
    @ObservedObject var m: QueueModel
    @State private var hovering = false
    var body: some View {
        VStack(spacing:0) {
            HStack(spacing:10) {
                artwork("mark").resizable().frame(width:25,height:25)
                Text("cqdsraw").font(.system(size:20,weight:.bold,design:.rounded)).tracking(-0.5)
                Spacer()
                Button { m.showHelp.toggle() } label: {
                    Image(systemName:"questionmark.circle").font(.system(size:17)).foregroundStyle(muted)
                }.buttonStyle(.plain).help("使用说明")
                .popover(isPresented:$m.showHelp,arrowEdge:.bottom) { HelpView() }
            }
            .padding(.leading,92).padding(.trailing,22).frame(height:56)
            .background(panel).overlay(alignment:.bottom) { DividerLine() }
            HStack(spacing:0) {
                VStack(spacing:0) {
                    HStack(spacing:10) {
                        Text("照片队列").font(.system(size:17,weight:.semibold)).foregroundStyle(primary)
                        Text("\(m.rows.count)").font(.system(size:12,weight:.semibold,design:.rounded)).foregroundStyle(muted)
                            .padding(.horizontal,8).frame(height:21).background(field,in:Capsule())
                        Spacer()
                        if !m.rows.isEmpty {
                            Button { m.pick(false) } label: { Label("添加照片",systemImage:"photo.badge.plus") }
                            Button { m.pick(true) } label: { Label("添加文件夹",systemImage:"folder.badge.plus") }
                            Button { m.clear() } label: { Image(systemName:"trash").foregroundStyle(muted).padding(.leading,5) }.help("清空队列，保留所有文件")
                        }
                    }.buttonStyle(.plain).foregroundStyle(mint).disabled(m.busy)
                    .frame(height:66)
                    Group {
                        if m.rows.isEmpty { EmptyViewArea(m:m,hovering:hovering) }
                        else { PhotoList(m:m).overlay {
                            if hovering { RoundedRectangle(cornerRadius:12).fill(mint.opacity(0.09)).strokeBorder(mint,lineWidth:2) }
                        } }
                    }.frame(maxWidth:.infinity,maxHeight:.infinity)
                    HStack {
                        if m.importing {
                            ProgressView().controlSize(.small); Text("正在扫描照片…")
                        } else if m.running {
                            Text("正在导出  \(min(m.completed+1,m.total)) / \(m.total)").monospacedDigit()
                            ProgressView(value:Double(m.completed),total:Double(max(1,m.total))).tint(mint).padding(.leading,10)
                        } else if !m.message.isEmpty {
                            Text(m.message).lineLimit(2)
                            Spacer()
                            if m.failures > 0 {
                                Button("重试失败项") { m.start(m.rows.filter{$0.status.failed}) }.foregroundStyle(mint).disabled(!m.canExport)
                            }
                            if let url = m.lastOutput {
                                Button("查看文件") { NSWorkspace.shared.activateFileViewerSelecting([url]) }.foregroundStyle(mint)
                            }
                        } else if !m.rows.isEmpty {
                            Text("共 \(m.rows.count) 张  ·  \(m.size)")
                            Spacer()
                            Text("可继续拖入照片或文件夹")
                        } else {
                            Image(systemName:"lock.shield").foregroundStyle(mint)
                            Text("本地处理，保留 RAW 原片")
                        }
                        if m.rows.isEmpty { Spacer() }
                    }.buttonStyle(.plain).font(.system(size:12)).foregroundStyle(muted).frame(height:52)
                }
                .padding(.horizontal,25).background(canvas)
                .dropDestination(for:URL.self) { urls,_ in
                    guard !m.busy else { return false }
                    m.add(urls); return true
                } isTargeted: { hovering = $0 && !m.busy }
                Rectangle().fill(line).frame(width:1)
                ExportView(m:m).frame(width:310).background(panel)
            }
        }.foregroundStyle(primary).tint(mint).background(canvas).ignoresSafeArea(.container,edges:.top)
    }
}

struct EmptyViewArea: View {
    @ObservedObject var m: QueueModel
    var hovering: Bool
    var body: some View {
        VStack(spacing:0) {
            Spacer()
            artwork("landscape").resizable().scaledToFit().frame(width:211,height:148)
                .shadow(color:mint.opacity(0.10),radius:32)
            Text(hovering ? "松开以添加照片" : "拖入 RAW 照片或文件夹").font(.system(size:22,weight:.semibold)).padding(.top,15)
            Text("支持批量转换，自动扫描子文件夹").font(.system(size:13)).foregroundStyle(muted).padding(.top,9)
            HStack(spacing:12) {
                Button { m.pick(false) } label: { Label("添加照片",systemImage:"plus").frame(minWidth:87) }.buttonStyle(Press(active:true,height:38))
                Button { m.pick(true) } label: { Label("添加文件夹",systemImage:"folder").frame(minWidth:87) }.buttonStyle(Press(height:38))
            }.disabled(m.busy).padding(.top,25)
            Spacer()
            HStack(spacing:0) {
                ForEach([("索尼","ARW"),("佳能","CR2 / CR3"),("尼康","NEF"),("松下","RW2"),("富士","RAF"),("大疆","DNG")],id:\.0) { brand,ext in
                    VStack(spacing:6) {
                        Text(brand).font(.system(size:12,weight:.medium)).foregroundStyle(muted)
                        Text(ext).font(.system(size:10,weight:.medium,design:.monospaced)).foregroundStyle(muted.opacity(0.78))
                    }.frame(maxWidth:.infinity)
                }
            }.padding(.horizontal,26).padding(.bottom,29)
        }.frame(maxWidth:.infinity,maxHeight:.infinity)
        .background(RadialGradient(colors:[mint.opacity(hovering ? 0.16 : 0.043),.clear],center:UnitPoint(x:0.5,y:0.38),startRadius:0,endRadius:305))
        .background(Color.white.opacity(0.014))
        .clipShape(RoundedRectangle(cornerRadius:17))
        .overlay(RoundedRectangle(cornerRadius:17).strokeBorder(hovering ? mint : Color.white.opacity(0.22),style:StrokeStyle(lineWidth:1.3,dash:[6,6])))
    }
}

struct PhotoList: View {
    @ObservedObject var m: QueueModel
    var body: some View {
        ScrollView {
            LazyVStack(spacing:0) {
                ForEach(m.rows) { row in
                    ItemView(row:row,disabled:m.busy) { m.remove(row) }
                    DividerLine()
                }
            }
        }.background(Color.white.opacity(0.024),in:RoundedRectangle(cornerRadius:12))
        .clipShape(RoundedRectangle(cornerRadius:12))
    }
}
struct ItemView: View {
    @ObservedObject var row: Row
    var disabled: Bool
    var remove: () -> Void
    @State var thumb: CGImage?
    var body: some View {
        HStack(spacing:14) {
            ZStack {
                Color.black.opacity(0.25)
                if let thumb { Image(decorative:thumb,scale:2).resizable().scaledToFit() }
                else { Image(systemName:"photo").foregroundStyle(muted) }
            }.frame(width:66,height:48).clipShape(RoundedRectangle(cornerRadius:6))
            .task(id:row.id) { if thumb == nil { thumb = await Thumbnails.load(row.id) } }
            VStack(alignment:.leading,spacing:5) {
                Text(row.id.lastPathComponent).fontWeight(.medium)
                Text(row.photo.size+"  ·  "+row.id.deletingLastPathComponent().lastPathComponent).font(.system(size:11)).foregroundStyle(muted)
            }.lineLimit(1).truncationMode(.middle).help(row.id.path)
            Spacer()
            Group {
                switch row.status {
                case .waiting: Text("待导出").foregroundStyle(muted)
                case .exporting: ProgressView().controlSize(.small); Text("转换中").foregroundStyle(mint)
                case .done(let out):
                    Button { NSWorkspace.shared.activateFileViewerSelecting([out]) } label: {
                        Label("已导出 · "+out.pathExtension.uppercased(),systemImage:"checkmark.circle.fill").foregroundStyle(mint)
                    }.help("在访达中显示 "+out.lastPathComponent)
                case .failed(let reason):
                    Text(reason).foregroundStyle(.orange).lineLimit(2).frame(maxWidth:185,alignment:.trailing).help(reason)
                }
            }.font(.system(size:12))
            Button(action:remove) { Image(systemName:"xmark").foregroundStyle(muted).frame(width:24,height:24) }
                .help("从队列移除").disabled(disabled)
        }.buttonStyle(.plain).padding(.horizontal,14).frame(height:74)
    }
}

struct HelpView: View {
    var body: some View {
        VStack(alignment:.leading,spacing:13) {
            Text("cqdsraw  ·  使用说明").font(.headline)
            Text("添加照片 ⌘O 或文件夹 ⇧⌘O，调整右侧选项后按 ⌘E 导出。开启自动导出后，仅自动处理新添加的照片。")
            Text("JPG 质量范围为 0–100%，100% 仍是有损压缩。PNG 以 16 位无损保存显影结果，文件较大。两种格式均按解码器原尺寸输出 sRGB。")
            Text("相同名称会自动追加编号。点队列中的“已导出”可在访达中查看结果。清空队列不删除文件。")
            Text("支持 ARW、SR2、SRF、CR2、CR3、CRW、NEF、NRW、RW2、RAW、RAF、DNG。具体取决于机型和压缩模式。")
            Text("版本 1.0  ·  Apple Core Image + LibRaw 0.22.3").font(.caption).foregroundStyle(muted)
        }.lineSpacing(3).fixedSize(horizontal:false,vertical:true).frame(width:318).padding(22)
    }
}
