import Foundation
import Network

protocol ApiResource: AnyObject {
    var resourceName: String { get }
    var isRequired: Bool { get }

    func reload() throws
}

extension ApiResource {
    var isRequired: Bool { true }
}

enum ApiSyncStatus {
    case initializing
    case current
    case recent
    case unverified
}

final class ApiSync: ObservableObject {
    private static let baseURL = ProcessInfo.processInfo.environment["GO_API_BASE_URL"].flatMap(URL.init(string:))
        ?? URL(string: "https://general-online-zh.web.app/api/")!
    private static let tickInterval: TimeInterval = 5 * 60
    private static let requestTimeout: TimeInterval = 10
    private static let freshnessWindow: TimeInterval = 60 * 60
    private static let okStatus = 200
    private static let notModifiedStatus = 304

    private static let session: URLSession = {
        let configuration = URLSessionConfiguration.default
        configuration.urlCache = nil
        configuration.requestCachePolicy = .reloadIgnoringLocalCacheData
        return URLSession(configuration: configuration)
    }()

    let resources: [ApiResource]

    @Published private(set) var status: ApiSyncStatus = .initializing
    @Published private(set) var isDiskAccessDenied = false

    private let monitor = NWPathMonitor()
    private var tickTimer: Timer?
    private var expiryTimer: Timer?
    private var isTicking = false
    private var isOnline = false
    private var lastTickSucceeded: Bool?
    private var lastSuccessAt: Date?

    init(resources: [ApiResource]) {
        self.resources = resources
    }

    private var resolvedStatus: ApiSyncStatus {
        guard let lastTickSucceeded else { return .initializing }
        guard let lastSuccessAt, Date().timeIntervalSince(lastSuccessAt) < Self.freshnessWindow else {
            return .unverified
        }

        return lastTickSucceeded ? .current : .recent
    }

    func start() {
        resources.forEach(reload)
        startMonitor()

        tickTimer = Timer.scheduledTimer(withTimeInterval: Self.tickInterval, repeats: true) { [weak self] _ in
            self?.tick()
        }

        tick()
    }

    func tick() {
        guard !isTicking else { return }
        isTicking = true

        let group = DispatchGroup()
        var failedCount = 0

        for resource in resources {
            group.enter()
            fetch(resource) { succeeded in
                if !succeeded && resource.isRequired {
                    failedCount += 1
                }

                group.leave()
            }
        }

        group.notify(queue: .main) { [weak self] in
            self?.finishTick(succeeded: failedCount == 0)
        }
    }

    private func fetch(_ resource: ApiResource, completion: @escaping (Bool) -> Void) {
        Self.session.dataTask(with: makeRequest(for: resource)) { [weak self] data, response, error in
            let httpResponse = response as? HTTPURLResponse

            DispatchQueue.main.async {
                guard let self, error == nil, let httpResponse else {
                    completion(false)
                    return
                }

                completion(self.handle(httpResponse, data: data, for: resource))
            }
        }.resume()
    }

    private func makeRequest(for resource: ApiResource) -> URLRequest {
        var request = URLRequest(url: Self.baseURL.appendingPathComponent(resource.resourceName))
        request.timeoutInterval = Self.requestTimeout

        if let etag = ApiCache.etag(of: resource.resourceName) {
            request.setValue(etag, forHTTPHeaderField: "If-None-Match")
        }

        return request
    }

    private func handle(_ response: HTTPURLResponse, data: Data?, for resource: ApiResource) -> Bool {
        if response.statusCode == Self.notModifiedStatus {
            return true
        }

        guard response.statusCode == Self.okStatus, let data else { return false }
        return store(data, etag: response.value(forHTTPHeaderField: "ETag"), for: resource)
    }

    private func store(_ data: Data, etag: String?, for resource: ApiResource) -> Bool {
        do {
            try ApiCache.write(data, as: resource.resourceName, etag: etag)
        } catch {
            isDiskAccessDenied = true
            return false
        }

        reload(resource)
        return true
    }

    private func reload(_ resource: ApiResource) {
        do {
            try resource.reload()
        } catch {
            isDiskAccessDenied = true
        }
    }

    private func finishTick(succeeded: Bool) {
        isTicking = false
        lastTickSucceeded = succeeded

        if succeeded {
            lastSuccessAt = Date()
            scheduleExpiry()
        }

        status = resolvedStatus
    }

    private func scheduleExpiry() {
        expiryTimer?.invalidate()
        expiryTimer = Timer.scheduledTimer(withTimeInterval: Self.freshnessWindow, repeats: false) { [weak self] _ in
            guard let self else { return }
            self.status = self.resolvedStatus
        }
    }

    private func startMonitor() {
        monitor.pathUpdateHandler = { [weak self] path in
            let isSatisfied = path.status == .satisfied

            DispatchQueue.main.async {
                self?.handlePath(isSatisfied: isSatisfied)
            }
        }

        monitor.start(queue: DispatchQueue(label: "ApiSync.monitor"))
    }

    private func handlePath(isSatisfied: Bool) {
        let cameOnline = isSatisfied && !isOnline
        isOnline = isSatisfied

        guard cameOnline else { return }
        tick()
    }
}
