import SwiftUI

struct ExportView: View {
    @ObservedObject var m: QueueModel
    var body: some View {
        VStack(alignment:.leading,spacing:0) {
            VStack(alignment:.leading,spacing:0) {
                HStack {
                    Text("导出设置").font(.system(size:17,weight:.semibold))
                    Spacer()
                    Button { m.settings = Settings(); m.automatic = false } label: {
                        Image(systemName:"arrow.counterclockwise").foregroundStyle(muted)
                    }.buttonStyle(.plain).help("恢复默认设置")
                }.frame(height:66)
                Text("导出格式").fontWeight(.medium)
                HStack(spacing:5) {
                    ForEach([false,true],id:\.self) { png in
                        let selected = m.settings.png == png
                        Button { m.settings.png = png } label: {
                            Text(png ? "PNG" : "JPG").font(.system(size:13,weight:.semibold))
                                .frame(maxWidth:.infinity).frame(height:31)
                                .foregroundStyle(selected ? mint : muted)
                                .background(selected ? mint.opacity(0.14) : .clear,in:RoundedRectangle(cornerRadius:7))
                                .overlay(RoundedRectangle(cornerRadius:7).strokeBorder(selected ? mint.opacity(0.5) : .clear))
                                .contentShape(Rectangle())
                        }.buttonStyle(.plain)
                    }
                }.padding(4).background(Color.black.opacity(0.23),in:RoundedRectangle(cornerRadius:10)).padding(.top,10)
                Group {
                    if m.settings.png {
                        VStack(alignment:.leading,spacing:10) {
                            HStack {
                                Text("导出质量").fontWeight(.medium)
                                Spacer()
                                Text("16 位无损").foregroundStyle(mint).fontWeight(.medium)
                            }
                            Text("保留显影后的色彩细节，文件体积较大。").font(.system(size:12)).foregroundStyle(muted).fixedSize(horizontal:false,vertical:true)
                        }
                    } else { Quality(value:$m.settings.quality) }
                }.frame(height:85).padding(.top,16)
                DividerLine().padding(.vertical,20)
                Text("导出位置").fontWeight(.medium).padding(.bottom,10)
                ForEach(Destination.allCases,id:\.self) { place in
                    Button {
                        if place == .chosen && m.settings.other == nil { m.destination() }
                        else { m.settings.location = place }
                    } label: {
                        HStack(spacing:10) {
                            let selected = place == m.settings.location
                            Circle().strokeBorder(selected ? mint : muted.opacity(0.65),lineWidth:1.3)
                                .overlay { if selected { Circle().fill(mint).padding(4) } }.frame(width:15,height:15)
                            Text(place.rawValue)
                            Spacer()
                            if place == .chosen { Image(systemName:"folder").foregroundStyle(muted) }
                        }.frame(height:32).contentShape(Rectangle())
                    }.buttonStyle(.plain)
                    if m.settings.location == place {
                        switch place {
                        case .subfolder:
                            HStack(spacing:8) {
                                Image(systemName:"folder").foregroundStyle(muted)
                                TextField("文件夹名称",text:$m.settings.name).textFieldStyle(.plain)
                            }.padding(.horizontal,10).frame(height:33).background(field,in:RoundedRectangle(cornerRadius:7))
                            .overlay(RoundedRectangle(cornerRadius:7).strokeBorder(line)).padding(.leading,25).padding(.vertical,4)
                        case .chosen:
                            Button { m.destination() } label: {
                                HStack {
                                    Text(m.settings.other?.path ?? "选择文件夹").lineLimit(1).truncationMode(.middle)
                                    Spacer()
                                    Text("更改").foregroundStyle(mint)
                                }.font(.system(size:12)).padding(.horizontal,10).frame(height:33)
                                    .background(field,in:RoundedRectangle(cornerRadius:7))
                            }.buttonStyle(.plain).padding(.leading,25).padding(.vertical,4).help(m.settings.other?.path ?? "")
                        default: EmptyView()
                        }
                    }
                }
                Spacer(minLength:12)
                DividerLine().padding(.bottom,15)
                HStack { Text("导入后自动导出"); Spacer(); Toggle("导入后自动导出",isOn:$m.automatic).labelsHidden().toggleStyle(.switch).controlSize(.small) }.frame(height:24)
                    .help("使用当前设置自动导出新添加的照片")
            }.disabled(m.busy)
            HStack(spacing:6) {
                if let issue = m.settings.issue {
                    Image(systemName:"exclamationmark.triangle"); Text(issue)
                } else {
                    Image(systemName:"checkmark.shield"); Text("原尺寸导出 · 同名文件自动编号")
                }
            }.foregroundStyle(m.settings.issue == nil ? muted : .orange).font(.system(size:11.5)).frame(height:40)
            if m.running {
                Button { m.cancel() } label: {
                    Label(m.stopping ? "正在停止…" : "停止导出",systemImage:"stop.fill").frame(maxWidth:.infinity)
                }.buttonStyle(Press(height:43)).disabled(m.stopping)
            } else {
                Button { m.start() } label: {
                    Label(m.rows.isEmpty ? "开始导出" : "导出全部  (\(m.rows.count))",systemImage:"square.and.arrow.up")
                        .font(.system(size:14,weight:.semibold)).frame(maxWidth:.infinity)
                }.buttonStyle(Press(active:true,height:43)).disabled(!m.canExport)
            }
        }.padding(.horizontal,23).padding(.bottom,22)
    }
}

struct Quality: View {
    @Binding var value: Int
    @FocusState var focus: Bool
    @State private var blank = false
    var body: some View {
        VStack(spacing:5) {
            HStack {
                Text("导出质量").fontWeight(.medium)
                Spacer()
                HStack(spacing:2) {
                    TextField("0",text:Binding(get:{ blank && focus ? "" : String(value) },set:{ s in
                        let clean = String(s.filter(\.isNumber).prefix(3))
                        value = min(100,Int(clean) ?? 0)
                        blank = clean.isEmpty
                    })).frame(width:31).multilineTextAlignment(.trailing).textFieldStyle(.plain)
                    .focused($focus).onSubmit { focus = false }
                    .onChange(of:focus) { _,v in if !v { blank = false } }
                    .onChange(of:value) { _,v in if v != 0 { blank = false } }
                    Text("%")
                }.monospacedDigit().foregroundStyle(mint).padding(.horizontal,8).frame(height:27)
                    .background(field,in:RoundedRectangle(cornerRadius:6))
            }
            Slider(value:Binding(get:{Double(value)},set:{ v in
                focus = false; value = Int(v.rounded())
            }),in:0...100).accessibilityLabel("JPG 导出质量")
            HStack { Text("较小文件"); Spacer(); Text("最佳画质") }.font(.system(size:11)).foregroundStyle(muted)
        }
    }
}
