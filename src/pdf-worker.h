#pragma once
#include "pdf-job-queue.h"
#include "pdf-source-process.h"
// Background PDF worker thread and its result messages.
// Internal fragment of main.cpp: include it only from there, after the Windows/PDFium headers.
namespace {
struct Result {
    enum Kind { Image, Opened, Password, Failure, Search, Printed, Geometry, Copied, OutlineReady, LinksReady, LinkFollowed, OutlineFollowed, Closed, SearchCount, SearchHighlights, Thumbnail } kind = Failure;
    DocumentOutline outline;
    PageCoordinates coordinates;
    std::vector<PageLink> links;
    LinkTarget linkTarget;
    unsigned long long document = 0, revision = 0, viewVersion = 0;
    int rotation = 0;
    int page = 0, pages = 0, width = 0, height = 0, match = -1;
    double milliseconds = 0;
    double scale = 1;
    double pageWidth = 0, pageHeight = 0;
    int ordinal = 0;
    bool complete = false;
    bool copyAllowed = false;
    bool printAllowed = false;
    std::vector<TextBox> boxes;
    std::vector<unsigned int> chars;
    std::wstring text;
    std::wstring message;
    std::vector<unsigned char> pixels;
};

// All PDFium calls and handles live on this single worker thread.
class PdfWorker {
    HWND owner_;
    std::mutex mutex_;
    std::condition_variable wake_;
    PdfJobQueue jobs_;
    bool stopping_ = false;
    FPDF_DOCUMENT pdf_ = nullptr;
    bool largeMode_ = false;
    int largePages_ = 0;
    bool largeCopyAllowed_ = false;
    bool largePrintAllowed_ = false;
    unsigned long largeError_ = 0;
    std::unique_ptr<PdfSourceProcess> source_;
    std::wstring sourcePath_;
    std::string sourcePassword_;
    std::wstring sourceHelper_;
    std::function<bool()> operationCancelled_;
    bool HasDoc() const { return pdf_ != nullptr || largeMode_; }
    bool IoCancelled() const {
        return cancelled_ || document_ != wantedDocument_ || (operationCancelled_ && operationCancelled_());
    }
    void CloseSource() {
        if (pdf_) { FPDF_CloseDocument(pdf_); pdf_ = nullptr; }
        largeMode_ = false; largePages_ = 0; largeCopyAllowed_ = largePrintAllowed_ = false; largeError_ = 0;
        source_.reset(); sourcePath_.clear();
        if (!sourcePassword_.empty()) SecureZeroMemory(sourcePassword_.data(), sourcePassword_.size());
        sourcePassword_.clear();
    }
    bool OpenSource() {
        largeMode_ = false; largePages_ = 0; largeCopyAllowed_ = largePrintAllowed_ = false; largeError_ = 0;
        source_ = std::make_unique<PdfSourceProcess>(sourceHelper_);
        source_->SetCancellation([this] { return IoCancelled(); });
        if (!source_->Open(sourcePath_)) return false;
        // The public FPDF_FILEACCESS ABI is 32-bit on Windows. For files > 4 GiB,
        // run PDFium natively inside the isolated helper process so 64-bit seeks
        // and cancellation both work without loading the file into RAM.
        if (source_->Length() > (std::numeric_limits<unsigned long>::max)()) {
            largeMode_ = source_->EngineOpen(sourcePassword_, largePages_, largeCopyAllowed_, largePrintAllowed_, largeError_);
            return largeMode_;
        }
        auto access = source_->Access();
        pdf_ = FPDF_LoadCustomDocument(&access, sourcePassword_.c_str());
        source_->FinishMetadata();
        return pdf_ != nullptr;
    }
    void RefineDestination(PdfDestination& destination, int page = -1, int annotation = -1) {
        if (!destination.AmbiguousCoordinate()) return;
        unsigned int mask = 0;
        if (source_ && source_->NullMask(page, annotation, destination.outlinePath, sourcePassword_, mask)) destination.ApplyNullMask(mask);
        else destination.page = -1; // Do not silently reinterpret an unresolved null as zero.
    }
    int rotation_ = 0;
    std::map<int, int> originalRotations_;
    FPDF_PAGE LoadPage(int index, bool original = false) {
        auto page = FPDF_LoadPage(pdf_, index);
        if (!page) return nullptr;
        auto entry = originalRotations_.find(index);
        if (entry == originalRotations_.end() && (rotation_ == 0 || original)) return page;
        int current = std::max(0, FPDFPage_GetRotation(page));
        if (entry == originalRotations_.end()) entry = originalRotations_.emplace(index, current).first;
        // Changes only the worker's in-memory document; never saved to the source PDF.
        int desired = (entry->second + (original ? 0 : rotation_)) % 4;
        if (current != desired) FPDFPage_SetRotation(page, desired);
        return page;
    }
    unsigned long long document_ = 0;
    std::atomic<unsigned long long> revision_{0};
    std::atomic<unsigned long long> wantedDocument_{0};
    std::atomic<unsigned long long> searchRevision_{0};
    std::atomic<unsigned long long> thumbnailRevision_{0};
    std::atomic<unsigned long long> navigationRevision_{0};
    std::atomic<bool> cancelled_{false};
    int searchPage_ = -1, searchIndex_ = -1;
    std::wstring lastQuery_, countedQuery_;
    SearchOptions lastSearchOptions_, countedOptions_;
    std::vector<int> countedPages_;
    struct CountRequest {
        std::wstring query; SearchOptions options;
        unsigned long long document = 0, revision = 0;
        int page = 0, selectedPage = 0, selectedIndex = 0, total = 0, ordinal = 0;
        std::vector<int> counts;
    };
    void QueueCountPage(std::shared_ptr<CountRequest> scan) {
        QueueBackground([this, scan] {
            operationCancelled_ = [this, scan] { return scan->revision != searchRevision_; };
            auto cancelled = [&] { return cancelled_ || !HasDoc() || scan->document != wantedDocument_ || scan->revision != searchRevision_; };
            if (cancelled()) return;
            int count = 0;
            if (largeMode_) {
                pdflarge::BinWriter req;
                req.Pod(scan->page); req.Pod(scan->selectedPage); req.Pod(scan->selectedIndex); req.Pod(rotation_);
                req.WString(scan->query); req.Pod(scan->options);
                std::vector<unsigned char> resp;
                int ordinalDelta = 0;
                if (!source_->EngineCall(pdfsource::EngineCountPage, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Pod(count) || !in.Pod(ordinalDelta)) return;
                scan->ordinal = static_cast<int>(std::min(2000000000LL, static_cast<long long>(scan->ordinal) + ordinalDelta));
            } else {
                auto page = LoadPage(scan->page);
                auto text = page ? FPDFText_LoadPage(page) : nullptr;
                VisitPdfMatches(text, scan->query, scan->options, [&](PdfTextMatch match) {
                    if (count < 2000000000) ++count;
                    if (scan->page < scan->selectedPage || (scan->page == scan->selectedPage && match.first <= scan->selectedIndex))
                        if (scan->ordinal < 2000000000) ++scan->ordinal;
                    return true;
                }, cancelled);
                if (text) FPDFText_ClosePage(text);
                if (page) FPDF_ClosePage(page);
            }
            if (cancelled()) return;
            scan->counts[scan->page] = count;
            scan->total = static_cast<int>(std::min(2000000000LL, static_cast<long long>(scan->total) + count));
            bool done = ++scan->page == static_cast<int>(scan->counts.size());
            if (done) { countedQuery_ = scan->query; countedOptions_ = scan->options; countedPages_ = scan->counts; }
            if (done || scan->page % 8 == 0) {
                auto result = std::make_unique<Result>(); result->kind = Result::SearchCount;
                result->text = scan->query; result->revision = scan->revision;
                result->match = scan->total; result->ordinal = scan->ordinal; result->complete = done;
                Send(std::move(result));
            }
            // One page per job lets rendering and interactions run between pages.
            if (!done) QueueCountPage(scan);
        });
    }
    static std::vector<TextBox> MatchBoxes(FPDF_PAGE page, FPDF_TEXTPAGE text, PdfTextMatch match) {
        std::vector<TextBox> boxes;
        int count = FPDFText_CountRects(text, match.first, match.count);
        for (int i = 0; i < count && i < 4096; ++i) {
            double left, right, top, bottom;
            if (FPDFText_GetRect(text, i, &left, &top, &right, &bottom)) boxes.push_back(PageBox(page, left, right, bottom, top));
        }
        return boxes;
    }
    std::thread thread_;

    void Send(std::unique_ptr<Result> result) {
        result->document = document_; result->rotation = rotation_;
        if (PostMessageW(owner_, Ready, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
    }
    void Queue(std::function<void()> job) {
        { std::lock_guard<std::mutex> lock(mutex_); jobs_.Push(std::move(job)); }
        wake_.notify_one();
    }
    void QueueBackground(std::function<void()> job, bool thumbnail = false) {
        { std::lock_guard<std::mutex> lock(mutex_); jobs_.PushBackground(std::move(job), thumbnail); }
        wake_.notify_one();
    }
    void Run() {
        FPDF_LIBRARY_CONFIG config{}; config.version = 2;
        FPDF_InitLibraryWithConfig(&config);
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [this] { return stopping_ || !jobs_.Empty(); });
                if (stopping_ && jobs_.Empty()) break;
                job = jobs_.Take();
            }
            operationCancelled_ = {};
            if (HasDoc() && source_ && source_->Interrupted() && !IoCancelled()) {
                // An aborted PDFium callback or killed large-engine helper can leave
                // no reusable parser state. Recreate the document before the next
                // operation; reading rotation_ is preserved across recovery.
                if (pdf_) { FPDF_CloseDocument(pdf_); pdf_ = nullptr; }
                largeMode_ = false; source_.reset(); originalRotations_.clear();
                if (!OpenSource() && !IoCancelled()) {
                    auto result = std::make_unique<Result>(); result->message = L"No se pudo retomar la lectura del PDF."; Send(std::move(result));
                }
            }
            job();
            operationCancelled_ = {};
        }
        CloseSource();
        FPDF_DestroyLibrary();
    }
public:
    explicit PdfWorker(HWND owner, std::wstring sourceHelper = {}) : owner_(owner), sourceHelper_(std::move(sourceHelper)), thread_([this] { Run(); }) {}
    ~PdfWorker() {
        cancelled_ = true;
        { std::lock_guard<std::mutex> lock(mutex_); stopping_ = true; }
        wake_.notify_one(); thread_.join();
    }
    void Load(std::wstring path, std::wstring password, unsigned long long document, bool suppliedPassword = false) {
        wantedDocument_ = document;
        ++searchRevision_;
        CancelThumbnails();
        ++revision_;
        Queue([this, path, password = std::move(password), document, suppliedPassword]() mutable {
            EraseSecretOnExit<wchar_t> wipePassword{password};
            if (cancelled_ || document != wantedDocument_) return;
            CloseSource();
            document_ = document; rotation_ = 0; originalRotations_.clear(); searchPage_ = searchIndex_ = -1; lastQuery_.clear(); countedQuery_.clear(); countedPages_.clear();
            auto encodedPassword = Utf8(password); EraseSecretOnExit<char> wipeEncoded{encodedPassword};
            sourcePath_ = path; sourcePassword_ = encodedPassword;
            bool opened = OpenSource();
            if (IoCancelled()) return;
            auto result = std::make_unique<Result>();
            if (!opened) {
                auto error = source_ && source_->Error() ? FPDF_ERR_FILE : (largeError_ ? largeError_ : FPDF_GetLastError());
                result->kind = error == FPDF_ERR_PASSWORD ? Result::Password : Result::Failure;
                result->message = PdfOpenErrorMessage(error, suppliedPassword);
            } else {
                result->kind = Result::Opened;
                if (largeMode_) {
                    result->pages = largePages_;
                    result->copyAllowed = largeCopyAllowed_;
                    result->printAllowed = largePrintAllowed_;
                } else {
                    result->pages = FPDF_GetPageCount(pdf_);
                    auto permissions = FPDF_GetDocPermissions(pdf_);
                    result->copyAllowed = (permissions & 16) != 0; result->printAllowed = (permissions & 4) != 0;
                }
                if (result->pages <= 0) { result->kind = Result::Failure; result->message = L"El PDF no tiene páginas válidas."; }
            }
            Send(std::move(result));
        });
    }
    void Close(unsigned long long document) {
        wantedDocument_ = document; ++revision_; ++searchRevision_; CancelThumbnails();
        Queue([this, document] {
            if (cancelled_ || document != wantedDocument_) return;
            CloseSource();
            document_ = document; rotation_ = 0; originalRotations_.clear(); searchPage_ = searchIndex_ = -1; lastQuery_.clear(); countedQuery_.clear(); countedPages_.clear();
            auto result = std::make_unique<Result>(); result->kind = Result::Closed;
            Send(std::move(result));
        });
    }
    void SetRotation(int rotation, unsigned long long document) {
        ++revision_; ++searchRevision_; CancelThumbnails();
        Queue([this, rotation, document] {
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            rotation_ = rotation; searchPage_ = searchIndex_ = -1; lastQuery_.clear(); countedQuery_.clear(); countedPages_.clear();
        });
    }
    void LoadOutline(unsigned long long document) {
        Queue([this, document] {
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::OutlineReady;
            if (largeMode_) {
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineOutline, {}, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                DWORD count = 0;
                if (!in.Pod(result->outline.limited) || !in.Pod(count) || count > 4096) return;
                result->outline.entries.resize(count);
                for (DWORD i = 0; i < count; ++i) {
                    auto& e = result->outline.entries[i];
                    if (!in.WString(e.title) || !in.Pod(e.parent) || !in.Pod(e.page) || !in.Dest(e.destination)) return;
                }
            } else {
                result->outline = ReadOutline(pdf_, [this, document] { return cancelled_ || document != wantedDocument_; });
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        });
    }
    void LoadLinks(int page, unsigned long long document) {
        Queue([this, page, document] {
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::LinksReady; result->page = page;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(page); req.Pod(rotation_);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineLinks, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Vec(result->links)) return;
            } else {
                auto pdfPage = LoadPage(page);
                if (pdfPage) {
                    result->links = ReadPageLinks(pdf_, pdfPage, [this, document] { return cancelled_ || document != wantedDocument_; });
                    FPDF_ClosePage(pdfPage);
                }
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        });
    }
    void FollowLink(int page, double x, double y, unsigned long long document, unsigned long long selection, DestinationViewport previous = {}) {
        auto navigation = ++navigationRevision_;
        Queue([this, page, x, y, document, selection, previous, navigation] {
            operationCancelled_ = [this, navigation] { return navigation != navigationRevision_; };
            if (IoCancelled()) return;
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::LinkFollowed; result->revision = selection;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(page); req.Pod(x); req.Pod(y); req.Pod(rotation_); req.Pod(previous);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineFollowLink, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Link(result->linkTarget)) return;
            } else {
                result->linkTarget = ResolvePageLink(pdf_, page, x, y, [this](int index) { return LoadPage(index); },
                    [this](PdfDestination& target, int source, int annotation) { RefineDestination(target, source, annotation); }, previous);
            }
            if (!IoCancelled()) Send(std::move(result));
        });
    }
    void FollowDestination(PdfDestination destination, unsigned long long document, unsigned long long interaction, DestinationViewport previous = {}) {
        auto navigation = ++navigationRevision_;
        Queue([this, destination, document, interaction, previous, navigation]() mutable {
            operationCancelled_ = [this, navigation] { return navigation != navigationRevision_; };
            if (IoCancelled()) return;
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::OutlineFollowed; result->revision = interaction;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Dest(destination); req.Pod(rotation_); req.Pod(previous);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineFollowDest, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Link(result->linkTarget)) return;
            } else {
                RefineDestination(destination);
                static_cast<DestinationLocation&>(result->linkTarget) = ResolveDestination(pdf_, destination, [this](int index) { return LoadPage(index); }, previous);
                result->linkTarget.hit = true;
            }
            if (!IoCancelled()) Send(std::move(result));
        });
    }
    unsigned long long Render(std::vector<int> requested, int viewportWidth, int viewportHeight, double zoom, ZoomMode mode, int gap,
        unsigned long long document, unsigned long long viewVersion) {
        auto revision = ++revision_;
        Queue([this, requested, viewportWidth, viewportHeight, zoom, mode, gap, revision, document, viewVersion] {
          operationCancelled_ = [this, revision] { return revision != revision_; };
          for (int page : requested) {
            if (cancelled_ || !HasDoc() || document != document_ || revision != revision_) return;
            auto result = std::make_unique<Result>(); result->revision = revision; result->viewVersion = viewVersion; result->page = page;
            if (largeMode_) {
                pdflarge::RenderParams params{};
                params.page = page; params.viewportWidth = viewportWidth; params.viewportHeight = viewportHeight;
                params.gap = gap; params.rotation = rotation_; params.zoom = zoom; params.mode = static_cast<int>(mode);
                pdflarge::BinWriter req; req.Pod(params);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineRender, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                pdflarge::RenderReplyHeader hdr{};
                if (!in.Pod(hdr) || !in.WString(result->message) || !in.Vec(result->pixels)) return;
                if (hdr.ok) {
                    result->kind = Result::Image;
                    result->width = hdr.width; result->height = hdr.height; result->scale = hdr.scale;
                    result->pageWidth = hdr.pageWidth; result->pageHeight = hdr.pageHeight;
                    result->coordinates = hdr.coordinates; result->milliseconds = hdr.milliseconds;
                }
                if (revision == revision_) Send(std::move(result));
                continue;
            }
            LARGE_INTEGER start{}, end{}, frequency{};
            QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&start);
            FPDF_PAGE pdfPage = LoadPage(page);
            if (!pdfPage) { result->message = PageFailureMessage(page, PageFailure::Read); Send(std::move(result)); continue; }
            double width = FPDF_GetPageWidth(pdfPage), height = FPDF_GetPageHeight(pdfPage);
            if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height))) {
                FPDF_ClosePage(pdfPage); result->message = PageFailureMessage(page, PageFailure::Dimensions); Send(std::move(result)); continue;
            }
            double scale = zoom;
            if (mode == ZoomMode::TwoThirds) {
                scale = TwoThirdsScale(width, height, viewportWidth, viewportHeight, gap);
            } else if (mode != ZoomMode::Manual || !(scale > 0)) {
                double widthScale = std::max(100, viewportWidth - 64) / width;
                double heightScale = viewportHeight > 0 ? std::max(100, viewportHeight - 64) / height : widthScale;
                scale = mode == ZoomMode::FitHeight ? heightScale :
                    mode == ZoomMode::FitPage ? std::min(widthScale, heightScale) : widthScale;
            }
            result->pageWidth = width; result->pageHeight = height;
            result->coordinates = ReadPageCoordinates(pdfPage);
            // Bound allocations before conversion to integers; never render giant pages unchecked.
            auto target = LimitRenderSize(width, height, scale);
            if (target.width <= 0 || target.height <= 0) {
                FPDF_ClosePage(pdfPage); result->message = PageFailureMessage(page, PageFailure::Dimensions);
                Send(std::move(result)); continue;
            }
            result->width = target.width; result->height = target.height; result->scale = target.scale;
            result->pixels.resize(static_cast<size_t>(result->width) * result->height * 4);
            FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(result->width, result->height, FPDFBitmap_BGRA, result->pixels.data(), result->width * 4);
            if (bitmap) {
                FPDFBitmap_FillRect(bitmap, 0, 0, result->width, result->height, 0xffffffff);
                struct PauseContext { PdfWorker* worker; unsigned long long revision; } context{this, revision};
                IFSDK_PAUSE pause{}; pause.version = 1; pause.user = &context;
                pause.NeedToPauseNow = [](IFSDK_PAUSE* value) -> FPDF_BOOL {
                    auto state = static_cast<PauseContext*>(value->user);
                    return state->worker->cancelled_ || state->revision != state->worker->revision_;
                };
                int state = FPDF_RenderPageBitmap_Start(bitmap, pdfPage, 0, 0, result->width, result->height, 0, FPDF_ANNOT, &pause);
                while (state == FPDF_RENDER_TOBECONTINUED && !cancelled_ && revision == revision_)
                    state = FPDF_RenderPage_Continue(pdfPage, &pause);
                FPDF_RenderPage_Close(pdfPage);
                FPDFBitmap_Destroy(bitmap);
                if (state == FPDF_RENDER_DONE) result->kind = Result::Image;
                else result->message = PageFailureMessage(page, PageFailure::Render);
            } else result->message = PageFailureMessage(page, PageFailure::Memory);
            FPDF_ClosePage(pdfPage); QueryPerformanceCounter(&end);
            result->milliseconds = 1000.0 * (end.QuadPart - start.QuadPart) / frequency.QuadPart;
            if (revision == revision_) Send(std::move(result));
          }
        });
        return revision;
    }
    void CancelThumbnails() {
        ++thumbnailRevision_;
        std::lock_guard<std::mutex> lock(mutex_); jobs_.CancelThumbnails();
    }
    unsigned long long StartThumbnailBatch() { CancelThumbnails(); return thumbnailRevision_; }
    void RenderThumbnail(int index, int maxWidth, int maxHeight, unsigned long long document, unsigned long long thumbRevision) {
        QueueBackground([this, index, maxWidth, maxHeight, document, thumbRevision] {
            operationCancelled_ = [this, thumbRevision] { return thumbRevision != thumbnailRevision_; };
            if (cancelled_ || !HasDoc() || document != document_ || document != wantedDocument_ || thumbRevision != thumbnailRevision_) return;
            if (largeMode_) {
                pdflarge::RenderParams params{};
                params.page = index; params.rotation = rotation_; params.thumbnail = true;
                params.maxWidth = maxWidth; params.maxHeight = maxHeight;
                pdflarge::BinWriter req; req.Pod(params);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineRender, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                pdflarge::RenderReplyHeader hdr{}; std::wstring ignoredMsg;
                auto result = std::make_unique<Result>();
                result->kind = Result::Thumbnail; result->page = index; result->revision = thumbRevision;
                if (!in.Pod(hdr) || !in.WString(ignoredMsg) || !in.Vec(result->pixels) || !hdr.ok) return;
                result->pageWidth = hdr.pageWidth; result->pageHeight = hdr.pageHeight;
                result->width = hdr.width; result->height = hdr.height;
                if (!cancelled_ && document == wantedDocument_ && thumbRevision == thumbnailRevision_) Send(std::move(result));
                return;
            }
            FPDF_PAGE pdfPage = LoadPage(index);
            if (!pdfPage) return;
            double pageWidth = FPDF_GetPageWidth(pdfPage), pageHeight = FPDF_GetPageHeight(pdfPage);
            if (!(pageWidth > 0 && pageHeight > 0 && std::isfinite(pageWidth) && std::isfinite(pageHeight))) {
                FPDF_ClosePage(pdfPage); return;
            }
            double scale = std::min(std::max(1, maxWidth) / pageWidth, std::max(1, maxHeight) / pageHeight);
            int width = std::max(1, std::min(maxWidth, static_cast<int>(std::round(pageWidth * scale))));
            int height = std::max(1, std::min(maxHeight, static_cast<int>(std::round(pageHeight * scale))));
            auto result = std::make_unique<Result>();
            result->kind = Result::Thumbnail;
            result->page = index;
            result->revision = thumbRevision;
            result->pageWidth = pageWidth; result->pageHeight = pageHeight;
            result->width = width; result->height = height;
            result->pixels.resize(static_cast<size_t>(width) * height * 4);
            FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(width, height, FPDFBitmap_BGRA, result->pixels.data(), width * 4);
            bool rendered = false;
            if (bitmap) {
                FPDFBitmap_FillRect(bitmap, 0, 0, width, height, 0xffffffff);
                struct PauseContext { PdfWorker* worker; unsigned long long revision; } context{this, thumbRevision};
                IFSDK_PAUSE pause{}; pause.version = 1; pause.user = &context;
                pause.NeedToPauseNow = [](IFSDK_PAUSE* value) -> FPDF_BOOL {
                    auto state = static_cast<PauseContext*>(value->user);
                    return state->worker->cancelled_ || state->revision != state->worker->thumbnailRevision_;
                };
                int state = FPDF_RenderPageBitmap_Start(bitmap, pdfPage, 0, 0, width, height, 0, FPDF_ANNOT, &pause);
                while (state == FPDF_RENDER_TOBECONTINUED && !cancelled_ && thumbRevision == thumbnailRevision_)
                    state = FPDF_RenderPage_Continue(pdfPage, &pause);
                FPDF_RenderPage_Close(pdfPage);
                FPDFBitmap_Destroy(bitmap);
                rendered = (state == FPDF_RENDER_DONE);
            }
            FPDF_ClosePage(pdfPage);
            if (rendered && !cancelled_ && document == wantedDocument_ && thumbRevision == thumbnailRevision_)
                Send(std::move(result));
        }, true);
    }
    void CancelSearch() { ++searchRevision_; }
    unsigned long long Search(std::wstring query, int page, unsigned long long document, bool backwards = false, SearchOptions options = {}) {
        auto searchRevision = ++searchRevision_;
        Queue([this, query, page, document, backwards, searchRevision, options] {
            operationCancelled_ = [this, searchRevision] { return searchRevision != searchRevision_; };
            auto cancelled = [&] { return cancelled_ || !HasDoc() || document != wantedDocument_ || searchRevision != searchRevision_; };
            if (cancelled() || document != document_ || query.empty()) return;
            auto result = std::make_unique<Result>(); result->kind = Result::Search;
            result->text = query; result->revision = searchRevision;
            bool continuing = query == lastQuery_ && options.SameQueryOptions(lastSearchOptions_) && searchPage_ == page;
            int limit = continuing ? searchIndex_ : (backwards ? 2000000000 : -1);
            if (largeMode_) {
                pdflarge::BinWriter req;
                req.WString(query); req.Pod(page); req.Pod(backwards); req.Pod(continuing); req.Pod(limit); req.Pod(rotation_); req.Pod(options);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineSearch, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                int matchPage = -1, matchIndex = -1;
                if (!in.Pod(matchPage) || !in.Pod(matchIndex) || !in.Pod(result->pageWidth) || !in.Pod(result->pageHeight) || !in.Vec(result->boxes)) return;
                if (matchPage >= 0 && matchIndex >= 0) {
                    result->page = matchPage; result->match = matchIndex;
                    searchPage_ = matchPage; searchIndex_ = matchIndex; lastQuery_ = query; lastSearchOptions_ = options;
                }
                if (!cancelled()) Send(std::move(result));
                return;
            }
            int count = FPDF_GetPageCount(pdf_);
            for (int step = 0; step <= count && !cancelled(); ++step) {
                int index = (page + (backwards ? -step : step) + count) % count;
                auto loaded = LoadPage(index);
                auto text = loaded ? FPDFText_LoadPage(loaded) : nullptr;
                PdfTextMatch chosen{-1, 0};
                VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                    bool eligible = step > 0 || (backwards ? match.first < limit : match.first > limit);
                    if (eligible) chosen = match;
                    return backwards || !eligible;
                }, cancelled);
                if (chosen.first >= 0 && !cancelled()) {
                    result->page = index; result->match = chosen.first;
                    result->pageWidth = FPDF_GetPageWidth(loaded); result->pageHeight = FPDF_GetPageHeight(loaded);
                    result->boxes = MatchBoxes(loaded, text, chosen);
                    searchPage_ = index; searchIndex_ = chosen.first; lastQuery_ = query; lastSearchOptions_ = options;
                }
                if (text) FPDFText_ClosePage(text);
                if (loaded) FPDF_ClosePage(loaded);
                if (chosen.first >= 0) break;
            }
            if (!cancelled()) Send(std::move(result));
        });
        return searchRevision;
    }
    void CountMatches(std::wstring query, SearchOptions options, unsigned long long document,
        unsigned long long revision, int selectedPage, int selectedIndex) {
        Queue([this, query, options, document, revision, selectedPage, selectedIndex] {
            operationCancelled_ = [this, revision] { return revision != searchRevision_; };
            auto cancelled = [&] { return cancelled_ || !HasDoc() || document != wantedDocument_ || revision != searchRevision_; };
            if (cancelled()) return;
            if (query == countedQuery_ && options.SameQueryOptions(countedOptions_) && !countedPages_.empty()) {
                int total = 0, ordinal = 0;
                for (int i = 0; i < static_cast<int>(countedPages_.size()); ++i) {
                    total = static_cast<int>(std::min(2000000000LL, static_cast<long long>(total) + countedPages_[i]));
                    if (i < selectedPage) ordinal = total;
                }
                if (largeMode_) {
                    pdflarge::BinWriter req;
                    req.Pod(selectedPage); req.Pod(selectedPage); req.Pod(selectedIndex); req.Pod(rotation_);
                    req.WString(query); req.Pod(options);
                    std::vector<unsigned char> resp; int pageCount = 0, ordDelta = 0;
                    if (!source_->EngineCall(pdfsource::EngineCountPage, req.data, resp)) return;
                    pdflarge::BinReader in(resp.data(), resp.size());
                    if (!in.Pod(pageCount) || !in.Pod(ordDelta)) return;
                    ordinal = static_cast<int>(std::min(2000000000LL, static_cast<long long>(ordinal) + ordDelta));
                } else {
                    auto loaded = LoadPage(selectedPage); auto text = loaded ? FPDFText_LoadPage(loaded) : nullptr;
                    VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                        if (match.first > selectedIndex) return false;
                        if (ordinal < 2000000000) ++ordinal; return true;
                    }, cancelled);
                    if (text) FPDFText_ClosePage(text); if (loaded) FPDF_ClosePage(loaded);
                }
                auto result = std::make_unique<Result>(); result->kind = Result::SearchCount;
                result->text = query; result->revision = revision; result->match = total;
                result->ordinal = ordinal; result->complete = true;
                if (!cancelled()) Send(std::move(result));
                return;
            }
            auto scan = std::make_shared<CountRequest>(); scan->query = query; scan->options = options;
            scan->document = document; scan->revision = revision;
            scan->selectedPage = selectedPage; scan->selectedIndex = selectedIndex;
            scan->counts.resize(largeMode_ ? largePages_ : FPDF_GetPageCount(pdf_));
            if (!scan->counts.empty()) QueueCountPage(scan);
        });
    }
    void PageMatches(int index, std::wstring query, SearchOptions options, unsigned long long document, unsigned long long revision) {
        Queue([this, index, query, options, document, revision] {
            operationCancelled_ = [this, revision] { return revision != searchRevision_; };
            auto cancelled = [&] { return cancelled_ || !HasDoc() || document != wantedDocument_ || revision != searchRevision_; };
            if (cancelled()) return;
            auto result = std::make_unique<Result>(); result->kind = Result::SearchHighlights;
            result->page = index; result->text = query; result->revision = revision;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(index); req.Pod(rotation_); req.WString(query); req.Pod(options);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EnginePageMatches, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Vec(result->boxes)) return;
            } else {
                auto page = LoadPage(index); auto text = page ? FPDFText_LoadPage(page) : nullptr;
                VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                    auto boxes = MatchBoxes(page, text, match);
                    for (const auto& box : boxes) if (result->boxes.size() < 2000) result->boxes.push_back(box);
                    return result->boxes.size() < 2000;
                }, cancelled);
                if (text) FPDFText_ClosePage(text); if (page) FPDF_ClosePage(page);
            }
            if (!cancelled()) Send(std::move(result));
        });
    }
    void TextGeometry(int page, unsigned long long document) {
        Queue([this, page, document] {
            if (cancelled_ || !HasDoc() || document != document_ || document != wantedDocument_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::Geometry; result->page = page;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(page); req.Pod(rotation_);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineTextGeometry, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.Pod(result->copyAllowed) || !in.WString(result->message) || !in.Vec(result->boxes) || !in.Vec(result->chars)) return;
            } else {
                result->copyAllowed = (FPDF_GetDocPermissions(pdf_) & 16) != 0;
                FPDF_PAGE pdfPage = LoadPage(page);
                FPDF_TEXTPAGE text = pdfPage ? FPDFText_LoadPage(pdfPage) : nullptr;
                int count = text ? FPDFText_CountChars(text) : 0;
                if (count > 200000) result->message = L"Esta página tiene demasiado texto para seleccionar.";
                else if (count > 0) {
                    result->boxes.resize(count);
                    result->chars.resize(count);
                    for (int i = 0; i < count && !cancelled_ && document == wantedDocument_; ++i) {
                        double left, right, bottom, top;
                        if (FPDFText_GetCharBox(text, i, &left, &right, &bottom, &top)) result->boxes[i] = PageBox(pdfPage, left, right, bottom, top);
                        result->chars[i] = static_cast<unsigned int>(FPDFText_GetUnicode(text, i));
                    }
                }
                if (text) FPDFText_ClosePage(text);
                if (pdfPage) FPDF_ClosePage(pdfPage);
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        });
    }
    void CopyText(int firstPage, int firstChar, int lastPage, int lastChar, unsigned long long document, unsigned long long selection) {
        Queue([this, firstPage, firstChar, lastPage, lastChar, document, selection] {
            if (cancelled_ || !HasDoc() || document != document_ || document != wantedDocument_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::Copied; result->revision = selection;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(firstPage); req.Pod(firstChar); req.Pod(lastPage); req.Pod(lastChar); req.Pod(rotation_);
                std::vector<unsigned char> resp;
                if (!source_->EngineCall(pdfsource::EngineCopyText, req.data, resp)) return;
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!in.WString(result->text) || !in.WString(result->message)) return;
            } else if (!(FPDF_GetDocPermissions(pdf_) & 16)) result->message = L"El documento no permite copiar texto con esta contraseña.";
            else {
                for (int i = firstPage; i <= lastPage && !cancelled_ && document == wantedDocument_; ++i) {
                    FPDF_PAGE pdfPage = LoadPage(i);
                    FPDF_TEXTPAGE text = pdfPage ? FPDFText_LoadPage(pdfPage) : nullptr;
                    if (!text) result->message = L"No se pudo leer todo el texto seleccionado.";
                    int total = text ? FPDFText_CountChars(text) : 0;
                    int start = i == firstPage ? firstChar : 0;
                    int end = i == lastPage ? std::min(total, lastChar + 1) : total;
                    int count = std::max(0, end - start);
                    if (count > 1000000 || result->text.size() + count > 1000000) result->message = L"La selección es demasiado grande para copiar de una vez.";
                    if (result->message.empty() && count) {
                        std::vector<unsigned short> buffer(static_cast<size_t>(count) + 1);
                        int written = FPDFText_GetText(text, start, count, buffer.data());
                        if (written > 1) {
                            if (!result->text.empty()) result->text += L"\r\n";
                            result->text.append(reinterpret_cast<wchar_t*>(buffer.data()), written - 1);
                        }
                    }
                    if (text) FPDFText_ClosePage(text);
                    if (pdfPage) FPDF_ClosePage(pdfPage);
                    if (!result->message.empty()) { result->text.clear(); break; }
                }
            }
            Send(std::move(result));
        });
    }
    void PrintDocument(HDC dc, int first, int last, unsigned long long document) {
        Queue([this, dc, first, last, document] {
            auto result = std::make_unique<Result>(); result->kind = Result::Printed;
            bool ok = !cancelled_ && HasDoc() && document == document_;
            bool printAllowed = largeMode_ ? largePrintAllowed_ : (pdf_ && (FPDF_GetDocPermissions(pdf_) & 4) != 0);
            if (ok && !printAllowed) {
                DeleteDC(dc); result->message = L"El documento no permite imprimir con esta contraseña.";
                Send(std::move(result)); return;
            }
            bool started = false;
            DOCINFOW info{}; info.cbSize = sizeof(info); info.lpszDocName = L"Chucao PDF Reader";
            if (ok) { started = StartDocW(dc, &info) > 0; ok = started; }
            for (int index = first; ok && index <= last; ++index) {
                if (cancelled_) { ok = false; break; }
                int availableW = GetDeviceCaps(dc, HORZRES), availableH = GetDeviceCaps(dc, VERTRES);
                if (largeMode_) {
                    pdflarge::RenderParams params{};
                    params.page = index; params.viewportWidth = availableW; params.viewportHeight = availableH;
                    params.mode = static_cast<int>(ZoomMode::FitPage); params.rotation = 0;
                    pdflarge::BinWriter req; req.Pod(params);
                    std::vector<unsigned char> resp; pdflarge::RenderReplyHeader hdr{}; std::wstring msg; std::vector<unsigned char> pixels;
                    ok = source_->EngineCall(pdfsource::EngineRender, req.data, resp);
                    if (ok) {
                        pdflarge::BinReader in(resp.data(), resp.size());
                        ok = in.Pod(hdr) && in.WString(msg) && in.Vec(pixels) && hdr.ok && hdr.width > 0 && hdr.height > 0 && !pixels.empty();
                    }
                    if (ok) ok = StartPage(dc) > 0;
                    if (ok) {
                        double scale = std::min(static_cast<double>(availableW) / hdr.width, static_cast<double>(availableH) / hdr.height);
                        int outW = std::max(1, static_cast<int>(hdr.width * scale)), outH = std::max(1, static_cast<int>(hdr.height * scale));
                        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                        bi.bmiHeader.biWidth = hdr.width; bi.bmiHeader.biHeight = -hdr.height;
                        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
                        ok = StretchDIBits(dc, (availableW - outW) / 2, (availableH - outH) / 2, outW, outH,
                            0, 0, hdr.width, hdr.height, pixels.data(), &bi, DIB_RGB_COLORS, SRCCOPY) > 0;
                        if (EndPage(dc) <= 0) ok = false;
                    }
                    continue;
                }
                FPDF_PAGE page = LoadPage(index, true);
                if (!page) { ok = false; break; }
                double w = FPDF_GetPageWidth(page), h = FPDF_GetPageHeight(page);
                double scale = (w > 0 && h > 0) ? std::min(availableW / w, availableH / h) : 0;
                ok = scale > 0 && StartPage(dc) > 0;
                if (ok) {
                    int outW = static_cast<int>(w * scale), outH = static_cast<int>(h * scale);
                    ok = FPDF_RenderPage(dc, page, (availableW - outW) / 2, (availableH - outH) / 2, outW, outH, 0, FPDF_PRINTING | FPDF_ANNOT) != 0;
                    if (EndPage(dc) <= 0) ok = false;
                }
                FPDF_ClosePage(page);
            }
            if (started) { if (ok) ok = EndDoc(dc) > 0; else AbortDoc(dc); }
            DeleteDC(dc); result->message = ok ? L"Documento enviado a la impresora." :
                L"No se pudo completar la impresión. Revisá la impresora y la cola de impresión.";
            Send(std::move(result));
        });
    }
};

} // namespace
