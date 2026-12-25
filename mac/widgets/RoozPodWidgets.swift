// RoozPod's widgets for the macOS widget gallery: today, the month and the prayer times.
//
// The app writes what they show (app/src-tauri/src/widgetkit.rs; widget_json in RoozPod 1) to widget.json in this
// extension's own folder, ~/Library/Containers/io.github.da3m0nz.RoozPod.Widgets/Data,
// because an extension signed ad hoc has no shared App Group. Without that file the
// widgets still show the Persian date, worked out here.
//
// Built by tools/mac_widgets.sh with swiftc; there is no Xcode project.
import CoreText
import SwiftUI
import WidgetKit

// MARK: - Data from the app

struct Model: Decodable {
    struct Prayer: Decodable { let name: String; let time: String; let at: Double }
    struct Weather: Decodable { let temp: String; let words: String; let code: Int; let day: Int }
    struct Day: Decodable {
        let start: Double
        let weekday, day, date, month, greg, hijri: String
        let holiday: Int
        let events: [String]
        let prayers: [Prayer]
        let weather: Weather?
    }
    struct MonthDay: Decodable { let n: String; let h: Int; let r: Int }
    struct Month: Decodable { let title: String; let offset: Int; let start: Double; let days: [MonthDay] }
    // absent with the «فصل» theme: the widget's own colours
    let accent: [String]?
    let red: [String]?
    let city: String
    let days: [Day]
    let months: [Month]

    static func load() -> Model? {
        let url = URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("widget.json")
        guard let data = try? Data(contentsOf: url) else { return nil }
        return try? JSONDecoder().decode(Model.self, from: data)
    }
    func day(at date: Date) -> Day? {
        let t = date.timeIntervalSince1970
        return days.last(where: { $0.start <= t }) ?? days.first
    }
}

// MARK: - The plain Persian date, when the app has not written anything yet

enum Fallback {
    static let calendar: Calendar = {
        var c = Calendar(identifier: .persian); c.locale = Locale(identifier: "fa_IR"); return c
    }()
    static func format(_ date: Date, _ pattern: String) -> String {
        let f = DateFormatter(); f.calendar = calendar; f.locale = Locale(identifier: "fa_IR"); f.dateFormat = pattern
        return f.string(from: date)
    }
    static func number(_ n: Int) -> String {
        let f = NumberFormatter(); f.locale = Locale(identifier: "fa_IR"); return f.string(from: NSNumber(value: n)) ?? "\(n)"
    }
    static func day(_ date: Date) -> Model.Day {
        let g = DateFormatter(); g.locale = Locale(identifier: "fa_IR"); g.dateFormat = "d MMMM y"
        return Model.Day(start: calendar.startOfDay(for: date).timeIntervalSince1970, weekday: format(date, "EEEE"),
                         day: format(date, "d"), date: format(date, "d MMMM y"), month: format(date, "MMMM y"),
                         greg: g.string(from: date), hijri: "", holiday: calendar.component(.weekday, from: date) == 6 ? 1 : 0,
                         events: [], prayers: [], weather: nil)
    }
    static func month(_ date: Date) -> Model.Month {
        let first = calendar.date(from: calendar.dateComponents([.year, .month], from: date)) ?? date
        let count = calendar.range(of: .day, in: .month, for: first)?.count ?? 30
        let offset = calendar.component(.weekday, from: first) % 7   // Saturday first
        let days = (1...count).map { d -> Model.MonthDay in
            let j = calendar.date(byAdding: .day, value: d - 1, to: first) ?? first
            return Model.MonthDay(n: number(d), h: calendar.component(.weekday, from: j) == 6 ? 1 : 0, r: 0)
        }
        return Model.Month(title: format(first, "MMMM y"), offset: offset, start: first.timeIntervalSince1970, days: days)
    }
}

// MARK: - Timeline

struct Entry: TimelineEntry {
    let date: Date
    let model: Model?
}

struct Provider: TimelineProvider {
    init() { Fonts.register() }
    func placeholder(in context: Context) -> Entry { Entry(date: Date(), model: nil) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) {
        completion(Entry(date: Date(), model: Model.load()))
    }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {
        let now = Date(), model = Model.load()
        // A new entry at each midnight and each prayer time, so the day and "the next prayer" change on time.
        var moments = Set<Double>()
        if let model = model {
            for d in model.days {
                moments.insert(d.start)
                for p in d.prayers { moments.insert(p.at) }
            }
        } else if let next = Fallback.calendar.date(byAdding: .day, value: 1, to: Fallback.calendar.startOfDay(for: now)) {
            moments.insert(next.timeIntervalSince1970)
        }
        let later = moments.filter { $0 > now.timeIntervalSince1970 }.sorted().prefix(30)
        let entries = [Entry(date: now, model: model)] + later.map { Entry(date: Date(timeIntervalSince1970: $0), model: model) }
        // Read the app's file again in a while: new weather, events and reminders.
        completion(Timeline(entries: entries, policy: .after(now.addingTimeInterval(20 * 60))))
    }
}

// MARK: - Look

enum Fonts {
    static var done = false
    static func register() {
        guard !done else { return }
        done = true
        for name in ["Vazirmatn-Regular", "Vazirmatn-Bold", "Doran-Bold"] {
            if let url = Bundle.main.url(forResource: name, withExtension: "ttf") {
                CTFontManagerRegisterFontsForURL(url as CFURL, .process, nil)
            }
        }
    }
    static func body(_ size: CGFloat, bold: Bool = false) -> Font { .custom(bold ? "Vazirmatn-Bold" : "Vazirmatn-Regular", size: size) }
    static func heading(_ size: CGFloat) -> Font { .custom("Doran-Bold", size: size) }
}

extension Color {
    init(hex: String) {
        let v = UInt32(hex.dropFirst(), radix: 16) ?? 0
        self.init(red: Double((v >> 16) & 255) / 255, green: Double((v >> 8) & 255) / 255, blue: Double(v & 255) / 255)
    }
}

struct Palette {
    let accent: Color, red: Color
    init(_ model: Model?, _ scheme: ColorScheme) {
        let i = scheme == .dark ? 1 : 0
        if let a = model?.accent, let r = model?.red, a.count == 2, r.count == 2 {
            accent = Color(hex: a[i]); red = Color(hex: r[i])
        } else {
            accent = Color(hex: i == 1 ? "#e0896a" : "#a5563a"); red = Color(hex: i == 1 ? "#ff7a6b" : "#b04028")
        }
    }
}

extension View {
    /// The widget's background and margins: the system's on macOS 14 and later, our own before.
    @ViewBuilder func widgetBox() -> some View {
        if #available(macOS 14.0, *) {
            self.containerBackground(for: .widget) { Color(nsColor: .windowBackgroundColor) }
        } else {
            self.padding(16)
        }
    }
    func persian() -> some View {
        self.environment(\.layoutDirection, .rightToLeft).environment(\.locale, Locale(identifier: "fa_IR"))
    }
}

func weatherSymbol(_ code: Int, day: Bool) -> String {
    switch code {
    case 0: return day ? "sun.max.fill" : "moon.stars.fill"
    case 1, 2: return day ? "cloud.sun.fill" : "cloud.moon.fill"
    case 3: return "cloud.fill"
    case 45, 48: return "cloud.fog.fill"
    case 51...57: return "cloud.drizzle.fill"
    case 61...67, 80...82: return "cloud.rain.fill"
    case 71...77, 85, 86: return "cloud.snow.fill"
    case 95...99: return "cloud.bolt.rain.fill"
    default: return "cloud.fill"
    }
}

// MARK: - «امروز»

struct TodayView: View {
    let entry: Entry
    @Environment(\.widgetFamily) var family
    @Environment(\.colorScheme) var scheme

    var body: some View {
        let day = entry.model?.day(at: entry.date) ?? Fallback.day(entry.date)
        let p = Palette(entry.model, scheme)
        HStack(alignment: .top, spacing: 16) {
            VStack(alignment: .leading, spacing: 0) {
                Text(day.weekday).font(Fonts.body(13, bold: true)).foregroundColor(day.holiday == 1 ? p.red : p.accent)
                Text(day.day).font(Fonts.heading(48)).foregroundColor(day.holiday == 1 ? p.red : .primary)
                    .minimumScaleFactor(0.6).lineLimit(1).padding(.top, 2)
                Text(day.month).font(Fonts.body(13)).foregroundColor(.secondary).lineLimit(1)
                Spacer(minLength: 4)
                if let w = day.weather {
                    HStack(spacing: 4) {
                        Image(systemName: weatherSymbol(w.code, day: w.day == 1)).symbolRenderingMode(.multicolor).font(.system(size: 13))
                        Text(w.temp).font(Fonts.body(13, bold: true)).environment(\.layoutDirection, .leftToRight)
                    }
                } else if family == .systemSmall {
                    Text(day.greg).font(Fonts.body(11)).foregroundColor(.secondary).lineLimit(1)
                }
            }
            .frame(maxWidth: family == .systemSmall ? .infinity : 118, maxHeight: .infinity, alignment: .topLeading)
            if family != .systemSmall {
                Divider()
                VStack(alignment: .leading, spacing: 6) {
                    Text(day.greg).font(Fonts.body(12)).foregroundColor(.secondary).lineLimit(1)
                    if !day.hijri.isEmpty { Text(day.hijri).font(Fonts.body(12)).foregroundColor(.secondary).lineLimit(1) }
                    if day.events.isEmpty {
                        Text("رویدادی ثبت نشده").font(Fonts.body(12)).foregroundColor(.secondary).padding(.top, 4)
                    } else {
                        ForEach(Array(day.events.prefix(family == .systemLarge ? 8 : 3).enumerated()), id: \.offset) { _, e in
                            HStack(alignment: .firstTextBaseline, spacing: 6) {
                                Circle().fill(p.accent).frame(width: 5, height: 5)
                                Text(e).font(Fonts.body(12)).lineLimit(1)
                            }
                        }.padding(.top, 2)
                    }
                    Spacer(minLength: 0)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            }
        }
        .persian().widgetBox()
    }
}

// MARK: - «تقویم ماه»

struct MonthView: View {
    let entry: Entry
    @Environment(\.widgetFamily) var family
    @Environment(\.colorScheme) var scheme

    var body: some View {
        let p = Palette(entry.model, scheme)
        let now = entry.date.timeIntervalSince1970
        let months = entry.model?.months ?? [Fallback.month(entry.date)]
        // The month that holds today, and today's place in it.
        let month = months.first(where: { m in
            let i = Int(((now - m.start) / 86400).rounded(.down)); return i >= 0 && i < m.days.count
        }) ?? months[0]
        let todayIndex = Int(((now - month.start) / 86400).rounded(.down))
        let large = family == .systemLarge
        let size: CGFloat = large ? 15 : 11
        let cells = Array(repeating: Model.MonthDay?.none, count: month.offset) + month.days.map { Optional($0) }
        let rows = (cells.count + 6) / 7
        VStack(spacing: large ? 6 : 1) {
            HStack {
                Text(month.title).font(Fonts.heading(large ? 22 : 15))
                Spacer()
                if let day = entry.model?.day(at: entry.date) {
                    Text(day.weekday).font(Fonts.body(large ? 13 : 11, bold: true)).foregroundColor(p.accent)
                }
            }.padding(.bottom, large ? 4 : 1)
            HStack(spacing: 0) {
                ForEach(Array(["ش", "ی", "د", "س", "چ", "پ", "ج"].enumerated()), id: \.offset) { i, w in
                    Text(w).font(Fonts.body(size - 1, bold: true)).foregroundColor(i == 6 ? p.red : .secondary).frame(maxWidth: .infinity)
                }
            }
            ForEach(0..<rows, id: \.self) { r in
                HStack(spacing: 0) {
                    ForEach(0..<7, id: \.self) { c in
                        let k = r * 7 + c
                        if k < cells.count, let d = cells[k] {
                            let isToday = k - month.offset == todayIndex
                            ZStack {
                                if isToday { Circle().fill(p.accent).frame(width: size * 1.9, height: size * 1.9) }
                                Text(d.n).font(Fonts.body(size, bold: isToday))
                                    .foregroundColor(isToday ? .white : d.h == 1 ? p.red : .primary)
                                if d.r == 1 && !isToday {
                                    Circle().fill(p.accent).frame(width: 3, height: 3).offset(y: size * 0.8)
                                }
                            }.frame(maxWidth: .infinity, maxHeight: .infinity)
                        } else {
                            Color.clear.frame(maxWidth: .infinity, maxHeight: .infinity)
                        }
                    }
                }
            }
        }
        .persian().widgetBox()
    }
}

// MARK: - «اوقات شرعی»

struct PrayerView: View {
    let entry: Entry
    @Environment(\.widgetFamily) var family
    @Environment(\.colorScheme) var scheme

    var body: some View {
        let p = Palette(entry.model, scheme)
        let now = entry.date.timeIntervalSince1970
        let all = (entry.model?.days ?? []).flatMap { $0.prayers }
        let today = entry.model?.day(at: entry.date)?.prayers ?? []
        let next = all.first(where: { $0.at > now })
        Group {
            if all.isEmpty {
                VStack(spacing: 6) {
                    Image(systemName: "moon.stars").font(.system(size: 22)).foregroundColor(p.accent)
                    Text("برای اوقات شرعی، روزپاد را باز کنید.").font(Fonts.body(12)).multilineTextAlignment(.center).foregroundColor(.secondary)
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            } else if family == .systemSmall, let next = next {
                VStack(alignment: .leading, spacing: 2) {
                    Text(entry.model?.city ?? "").font(Fonts.body(12)).foregroundColor(.secondary)
                    Spacer(minLength: 0)
                    Text(next.name).font(Fonts.body(14, bold: true)).foregroundColor(p.accent)
                    Text(next.time).font(Fonts.heading(34)).environment(\.layoutDirection, .leftToRight)
                    Text(Date(timeIntervalSince1970: next.at), style: .timer).font(Fonts.body(12)).foregroundColor(.secondary)
                        .environment(\.layoutDirection, .leftToRight)
                }.frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            } else {
                VStack(alignment: .leading, spacing: 4) {
                    HStack {
                        Text("اوقات شرعی").font(Fonts.heading(15))
                        Spacer()
                        Text(entry.model?.city ?? "").font(Fonts.body(12)).foregroundColor(.secondary)
                    }.padding(.bottom, 2)
                    let rows = (today.isEmpty ? all : today).prefix(6)
                    LazyVGrid(columns: [GridItem(.flexible(), spacing: 16), GridItem(.flexible())], alignment: .leading, spacing: 6) {
                        ForEach(Array(rows.enumerated()), id: \.offset) { _, q in
                            let isNext = q.at == next?.at
                            HStack {
                                Text(q.name).font(Fonts.body(12, bold: isNext)).lineLimit(1)
                                Spacer(minLength: 4)
                                Text(q.time).font(Fonts.body(12, bold: true)).environment(\.layoutDirection, .leftToRight)
                            }.foregroundColor(isNext ? p.accent : .primary)
                        }
                    }
                    Spacer(minLength: 0)
                }
            }
        }
        .persian().widgetBox()
    }
}

// MARK: - The widgets

struct TodayWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "today", provider: Provider()) { TodayView(entry: $0) }
            .configurationDisplayName("امروز")
            .description("تاریخ امروز به سه تقویم، با رویدادها و آب‌وهوا.")
            .supportedFamilies([.systemSmall, .systemMedium, .systemLarge])
    }
}

struct MonthWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "month", provider: Provider()) { MonthView(entry: $0) }
            .configurationDisplayName("تقویم ماه")
            .description("ماه جاری با تعطیلات و روزهای دارای یادآور.")
            .supportedFamilies([.systemMedium, .systemLarge])
    }
}

struct PrayerWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "prayer", provider: Provider()) { PrayerView(entry: $0) }
            .configurationDisplayName("اوقات شرعی")
            .description("اذان بعدی و اوقات شرعی امروز، به وقت شهر شما.")
            .supportedFamilies([.systemSmall, .systemMedium])
    }
}

@main
struct RoozPodWidgets: WidgetBundle {
    var body: some Widget {
        TodayWidget()
        MonthWidget()
        PrayerWidget()
    }
}
