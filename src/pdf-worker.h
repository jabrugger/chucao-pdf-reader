#pragma once
#include "pdf-job-queue.h"
#include "pdf-source-process.h"
// Background PDF worker thread and its result messages.
// Internal fragment of main.cpp: include it only from there, after the Windows/PDFium headers.
namespace {
struct Result {
    enum Kind { Image, Opened, Password, Failure, Search, Printed, Geometry, Copied, OutlineReady, LinksReady, LinkFollowed, OutlineFollowed, Closed, SearchCount, SearchHighlights, Thumbnail, Detail } kind = Failure;
    DocumentOutline outline;
    PageCoordinates coordinates;
    std::vector<PageLink> links;
    LinkTarget linkTarget;
    unsigned long long document = 0, revision = 0, viewVersion = 0;
    int rotation = 0;
    int page = 0, pages = 0, width = 0, height = 0, match = -1;
    // Detail only: which part of the page, laid out at fullWidth x fullHeight, the pixels cover.
    PixelRect region;
    int fullWidth = 0, fullHeight = 0;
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

struct DetailRequest { int page = 0; PixelRect region; int fullWidth = 0, fullHeight = 0; };

// Release native objects on every path, including an allocation that throws.
struct PdfPageCloser { void operator()(FPDF_PAGE page) const { FPDF_ClosePage(page); } };
struct PdfTextCloser { void operator()(FPDF_TEXTPAGE text) const { FPDFText_ClosePage(text); } };
struct PdfBitmapCloser { void operator()(FPDF_BITMAP bitmap) const { FPDFBitmap_Destroy(bitmap); } };
using PdfPageHandle = std::unique_ptr<std::remove_pointer_t<FPDF_PAGE>, PdfPageCloser>;
using PdfTextHandle = std::unique_ptr<std::remove_pointer_t<FPDF_TEXTPAGE>, PdfTextCloser>;
using PdfBitmapHandle = std::unique_ptr<std::remove_pointer_t<FPDF_BITMAP>, PdfBitmapCloser>;

// The isolated engine did not answer: it crashed, ran out of memory or was cancelled.
struct EngineFailure {};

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
                // A page the engine cannot read has no matches, as in the normal mode;
                // stopping here would leave the total unfinished forever.
                bool answered = source_->EngineCall(pdfsource::EngineCountPage, req.data, resp);
                pdflarge::BinReader in(resp.data(), resp.size());
                if (!answered || !in.Pod(count) || !in.Pod(ordinalDelta)) count = ordinalDelta = 0;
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

    void Send(std::unique_ptr<Result> result) { auto document = document_; Send(std::move(result), document); }
    void Send(std::unique_ptr<Result> result, unsigned long long document) {
        result->document = document; result->rotation = rotation_;
        if (PostMessageW(owner_, Ready, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
    }
    // `failure` fills the reply for a job that could not finish (engine crash or no
    // memory). Without a reply the window would wait for that result forever.
    void Queue(std::function<void()> job, std::function<void(Result&)> failure = {}) {
        auto guarded = [this, job = std::move(job), failure = std::move(failure)] {
            try { job(); }
            catch (...) {
                if (!failure || IoCancelled()) return;
                auto result = std::make_unique<Result>(); failure(*result); Send(std::move(result));
            }
        };
        { std::lock_guard<std::mutex> lock(mutex_); jobs_.Push(std::move(guarded)); }
        wake_.notify_one();
    }
    void QueueBackground(std::function<void()> job, bool thumbnail = false) {
        { std::lock_guard<std::mutex> lock(mutex_); jobs_.PushBackground(std::move(job), thumbnail); }
        wake_.notify_one();
    }
    // An aborted PDFium callback or killed large-engine helper can leave no reusable
    // parser state. Recreate the document before the next operation; reading
    // rotation_ is preserved across recovery.
    void RecoverSource() {
        if (!HasDoc() || !source_ || !source_->Interrupted() || IoCancelled()) return;
        if (pdf_) { FPDF_CloseDocument(pdf_); pdf_ = nullptr; }
        largeMode_ = false; source_.reset(); originalRotations_.clear();
        if (!OpenSource() && !IoCancelled()) {
            auto result = std::make_unique<Result>(); result->message = L"No se pudo retomar la lectura del PDF."; Send(std::move(result));
        }
    }
    std::vector<unsigned char> CallEngine(DWORD command, const std::vector<unsigned char>& request) {
        std::vector<unsigned char> response;
        if (!source_->EngineCall(command, request, response)) throw EngineFailure{};
        return response;
    }
    static void RequireReply(bool complete) { if (!complete) throw EngineFailure{}; }
    // Renders a whole page or, with a region, the visible part of a large one.
    // Returns false when the rest of the batch no longer matters.
    bool RenderPage(const pdflarge::RenderParams& params, unsigned long long revision, unsigned long long viewVersion) {
        const bool detail = !params.region.Empty();
        auto prepare = [&] {
            auto result = std::make_unique<Result>();
            result->revision = revision; result->viewVersion = viewVersion; result->page = params.page;
            if (detail) {
                result->kind = Result::Detail; result->region = params.region;
                result->fullWidth = params.fullWidth; result->fullHeight = params.fullHeight;
            }
            return result;
        };
        auto fail = [&](const std::wstring& message) {
            if (cancelled_ || revision != revision_) return false;
            auto result = prepare(); result->message = message; Send(std::move(result)); return true;
        };
        try {
            RecoverSource(); // A page that killed the helper must not take the next ones with it.
            if (cancelled_ || !HasDoc() || revision != revision_) return false;
            auto result = prepare();
            if (largeMode_) {
                pdflarge::BinWriter request; request.Pod(params);
                auto response = CallEngine(pdfsource::EngineRender, request.data);
                pdflarge::BinReader in(response.data(), response.size());
                pdflarge::RenderReplyHeader header{};
                RequireReply(in.Pod(header) && in.WString(result->message) && in.Vec(result->pixels));
                if (!header.ok) return fail(result->message);
                result->width = header.width; result->height = header.height; result->scale = header.scale;
                result->pageWidth = header.pageWidth; result->pageHeight = header.pageHeight;
                result->coordinates = header.coordinates; result->milliseconds = header.milliseconds;
            } else {
                LARGE_INTEGER start{}, end{}, frequency{};
                QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&start);
                PdfPageHandle page(LoadPage(params.page));
                if (!page) return fail(PageFailureMessage(params.page, PageFailure::Read));
                double width = FPDF_GetPageWidth(page.get()), height = FPDF_GetPageHeight(page.get());
                if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height)))
                    return fail(PageFailureMessage(params.page, PageFailure::Dimensions));
                result->pageWidth = width; result->pageHeight = height;
                result->coordinates = ReadPageCoordinates(page.get());
                // Bound allocations before conversion to integers; never render giant pages unchecked.
                auto plan = pdflarge::PlanRender(params, width, height);
                if (plan.width <= 0 || plan.height <= 0) return fail(PageFailureMessage(params.page, PageFailure::Dimensions));
                result->width = plan.width; result->height = plan.height; result->scale = plan.scale;
                result->pixels.resize(static_cast<size_t>(plan.width) * plan.height * 4);
                PdfBitmapHandle bitmap(FPDFBitmap_CreateEx(plan.width, plan.height, FPDFBitmap_BGRA, result->pixels.data(), plan.width * 4));
                if (!bitmap) return fail(PageFailureMessage(params.page, PageFailure::Memory));
                FPDFBitmap_FillRect(bitmap.get(), 0, 0, plan.width, plan.height, 0xffffffff);
                struct PauseContext { PdfWorker* worker; unsigned long long revision; } context{this, revision};
                IFSDK_PAUSE pause{}; pause.version = 1; pause.user = &context;
                pause.NeedToPauseNow = [](IFSDK_PAUSE* value) -> FPDF_BOOL {
                    auto state = static_cast<PauseContext*>(value->user);
                    return state->worker->cancelled_ || state->revision != state->worker->revision_;
                };
                int state = FPDF_RenderPageBitmap_Start(bitmap.get(), page.get(), plan.left, plan.top, plan.fullWidth, plan.fullHeight, 0, FPDF_ANNOT, &pause);
                while (state == FPDF_RENDER_TOBECONTINUED && !cancelled_ && revision == revision_)
                    state = FPDF_RenderPage_Continue(page.get(), &pause);
                FPDF_RenderPage_Close(page.get());
                if (state != FPDF_RENDER_DONE) return fail(PageFailureMessage(params.page, PageFailure::Render));
                QueryPerformanceCounter(&end);
                result->milliseconds = 1000.0 * (end.QuadPart - start.QuadPart) / frequency.QuadPart;
            }
            if (!detail) result->kind = Result::Image;
            if (revision == revision_) Send(std::move(result));
            return true;
        }
        catch (const EngineFailure&) { return fail(PageFailureMessage(params.page, PageFailure::Read)); }
        catch (const std::bad_alloc&) { return fail(PageFailureMessage(params.page, PageFailure::Memory)); }
    }

    // A print job owns a second copy of the document. Changing tabs, rotating or
    // cancelling reads in the window cannot interrupt it, and the worker prints one
    // page per turn so the reader keeps responding meanwhile.
    struct PrintJob {
        HDC dc = nullptr;
        int next = 0, last = 0;
        unsigned long long document = 0;
        std::unique_ptr<PdfSourceProcess> source;
        FPDF_DOCUMENT pdf = nullptr;
        bool large = false, started = false;
        PrintJob() = default;
        PrintJob(const PrintJob&) = delete;
        ~PrintJob() { Close(); }
        void Close() {
            if (pdf) { FPDF_CloseDocument(pdf); pdf = nullptr; }
            source.reset();
            if (started) { AbortDoc(dc); started = false; }
            if (dc) { DeleteDC(dc); dc = nullptr; }
        }
    };
    void FinishPrint(PrintJob& job, const std::wstring& message) {
        job.Close(); // Release the printer before telling the user.
        auto result = std::make_unique<Result>(); result->kind = Result::Printed; result->message = message;
        Send(std::move(result), job.document);
    }
    static const wchar_t* PrintFailureText() { return L"No se pudo completar la impresión. Revisá la impresora y la cola de impresión."; }
    bool OpenPrintSource(PrintJob& job) {
        job.source = std::make_unique<PdfSourceProcess>(sourceHelper_);
        job.source->SetCancellation([this] { return cancelled_.load(); });
        // A different size means the file was replaced: do not print something else.
        if (!job.source->Open(sourcePath_) || !source_ || job.source->Length() != source_->Length()) return false;
        if (job.source->Length() > (std::numeric_limits<unsigned long>::max)()) {
            int pages = 0; bool copy = false, print = false; unsigned long error = 0;
            job.large = job.source->EngineOpen(sourcePassword_, pages, copy, print, error);
            return job.large && print && job.last < pages;
        }
        auto access = job.source->Access();
        job.pdf = FPDF_LoadCustomDocument(&access, sourcePassword_.c_str());
        job.source->FinishMetadata();
        return job.pdf && (FPDF_GetDocPermissions(job.pdf) & 4) && job.last < FPDF_GetPageCount(job.pdf);
    }
    bool PrintLargePage(PdfSourceProcess& source, HDC dc, int index) {
        int availableW = GetDeviceCaps(dc, HORZRES), availableH = GetDeviceCaps(dc, VERTRES);
        pdflarge::RenderParams params{};
        params.page = index; params.viewportWidth = availableW; params.viewportHeight = availableH;
        params.mode = static_cast<int>(ZoomMode::FitPage); params.print = true;
        pdflarge::BinWriter request; request.Pod(params);
        std::vector<unsigned char> response, pixels; pdflarge::RenderReplyHeader header{}; std::wstring message;
        if (!source.EngineCall(pdfsource::EngineRender, request.data, response)) return false;
        pdflarge::BinReader in(response.data(), response.size());
        if (!in.Pod(header) || !in.WString(message) || !in.Vec(pixels) || !header.ok ||
            header.width <= 0 || header.height <= 0 || pixels.empty() || StartPage(dc) <= 0) return false;
        double scale = std::min(static_cast<double>(availableW) / header.width, static_cast<double>(availableH) / header.height);
        int outW = std::max(1, static_cast<int>(header.width * scale)), outH = std::max(1, static_cast<int>(header.height * scale));
        BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = header.width; info.bmiHeader.biHeight = -header.height;
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
        bool ok = StretchDIBits(dc, (availableW - outW) / 2, (availableH - outH) / 2, outW, outH,
            0, 0, header.width, header.height, pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY) > 0;
        return EndPage(dc) > 0 && ok;
    }
    static bool PrintPage(FPDF_PAGE page, HDC dc) {
        if (!page) return false;
        int availableW = GetDeviceCaps(dc, HORZRES), availableH = GetDeviceCaps(dc, VERTRES);
        double w = FPDF_GetPageWidth(page), h = FPDF_GetPageHeight(page);
        double scale = (w > 0 && h > 0) ? std::min(availableW / w, availableH / h) : 0;
        if (!(scale > 0) || StartPage(dc) <= 0) return false;
        int outW = static_cast<int>(w * scale), outH = static_cast<int>(h * scale);
        bool ok = FPDF_RenderPage(dc, page, (availableW - outW) / 2, (availableH - outH) / 2, outW, outH, 0, FPDF_PRINTING | FPDF_ANNOT) != 0;
        return EndPage(dc) > 0 && ok;
    }
    void FinishPrintedDocument(PrintJob& job, bool ok) {
        if (ok) { job.started = false; ok = EndDoc(job.dc) > 0; }
        FinishPrint(job, ok ? L"Documento enviado a la impresora." : PrintFailureText());
    }
    void QueuePrintPage(std::shared_ptr<PrintJob> job) {
        QueueBackground([this, job] {
            bool ok = false;
            try {
                if (!cancelled_) {
                    if (job->large) ok = PrintLargePage(*job->source, job->dc, job->next);
                    else ok = PrintPage(PdfPageHandle(FPDF_LoadPage(job->pdf, job->next)).get(), job->dc);
                }
            } catch (...) { ok = false; }
            if (ok && job->next < job->last) { ++job->next; QueuePrintPage(job); return; }
            FinishPrintedDocument(*job, ok);
        });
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
            // An exception must never leave this thread: it would end the whole app.
            try { RecoverSource(); job(); } catch (...) {}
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
        }, [this](Result& result) { CloseSource(); result.message = L"No hay memoria suficiente para abrir el PDF."; });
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
                auto resp = CallEngine(pdfsource::EngineOutline, {});
                pdflarge::BinReader in(resp.data(), resp.size());
                DWORD count = 0;
                RequireReply(in.Pod(result->outline.limited) && in.Pod(count) && count <= 4096);
                result->outline.entries.resize(count);
                for (DWORD i = 0; i < count; ++i) {
                    auto& e = result->outline.entries[i];
                    RequireReply(in.WString(e.title) && in.Pod(e.parent) && in.Pod(e.page) && in.Dest(e.destination));
                }
            } else {
                result->outline = ReadOutline(pdf_, [this, document] { return cancelled_ || document != wantedDocument_; });
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        }, [](Result& result) { result.kind = Result::OutlineReady; result.message = L"No se pudo leer el índice del documento."; });
    }
    void LoadLinks(int page, unsigned long long document) {
        Queue([this, page, document] {
            if (!HasDoc() || document != document_ || document != wantedDocument_ || cancelled_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::LinksReady; result->page = page;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(page); req.Pod(rotation_);
                auto resp = CallEngine(pdfsource::EngineLinks, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.Vec(result->links));
            } else {
                auto pdfPage = LoadPage(page);
                if (pdfPage) {
                    result->links = ReadPageLinks(pdf_, pdfPage, [this, document] { return cancelled_ || document != wantedDocument_; });
                    FPDF_ClosePage(pdfPage);
                }
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        }, [page](Result& result) { result.kind = Result::LinksReady; result.page = page; });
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
                auto resp = CallEngine(pdfsource::EngineFollowLink, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.Link(result->linkTarget));
            } else {
                result->linkTarget = ResolvePageLink(pdf_, page, x, y, [this](int index) { return LoadPage(index); },
                    [this](PdfDestination& target, int source, int annotation) { RefineDestination(target, source, annotation); }, previous);
            }
            if (!IoCancelled()) Send(std::move(result));
        }, [selection](Result& result) {
            result.kind = Result::LinkFollowed; result.revision = selection; result.message = L"No se pudo acceder al destino del enlace.";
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
                auto resp = CallEngine(pdfsource::EngineFollowDest, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.Link(result->linkTarget));
            } else {
                RefineDestination(destination);
                static_cast<DestinationLocation&>(result->linkTarget) = ResolveDestination(pdf_, destination, [this](int index) { return LoadPage(index); }, previous);
                result->linkTarget.hit = true;
            }
            if (!IoCancelled()) Send(std::move(result));
        }, [interaction](Result& result) {
            result.kind = Result::OutlineFollowed; result.revision = interaction;
            result.message = L"No se pudo acceder al destino de esta entrada del índice.";
        });
    }
    unsigned long long Render(std::vector<int> requested, int viewportWidth, int viewportHeight, double zoom, ZoomMode mode, int gap,
        unsigned long long document, unsigned long long viewVersion, std::vector<DetailRequest> details = {}) {
        auto revision = ++revision_;
        Queue([this, requested = std::move(requested), details = std::move(details), viewportWidth, viewportHeight, zoom, mode, gap, revision, document, viewVersion] {
            operationCancelled_ = [this, revision] { return revision != revision_; };
            if (cancelled_ || !HasDoc() || document != document_ || revision != revision_) return;
            pdflarge::RenderParams params{};
            params.viewportWidth = viewportWidth; params.viewportHeight = viewportHeight;
            params.gap = gap; params.rotation = rotation_; params.zoom = zoom; params.mode = static_cast<int>(mode);
            auto renderDetail = [&](const DetailRequest& detail) {
                auto part = params;
                part.page = detail.page; part.region = detail.region;
                part.fullWidth = detail.fullWidth; part.fullHeight = detail.fullHeight;
                return RenderPage(part, revision, viewVersion);
            };
            // Finish what is on screen before the neighbouring pages: details whose
            // preview is ready go first, the others right after their own page.
            for (const auto& detail : details)
                if (std::find(requested.begin(), requested.end(), detail.page) == requested.end() && !renderDetail(detail)) return;
            for (int page : requested) {
                params.page = page;
                if (!RenderPage(params, revision, viewVersion)) return;
                for (const auto& detail : details) if (detail.page == page && !renderDetail(detail)) return;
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
            PdfPageHandle pdfPage(LoadPage(index));
            if (!pdfPage) return;
            double pageWidth = FPDF_GetPageWidth(pdfPage.get()), pageHeight = FPDF_GetPageHeight(pdfPage.get());
            if (!(pageWidth > 0 && pageHeight > 0 && std::isfinite(pageWidth) && std::isfinite(pageHeight))) return;
            pdflarge::RenderParams params{};
            params.thumbnail = true; params.maxWidth = maxWidth; params.maxHeight = maxHeight;
            auto plan = pdflarge::PlanRender(params, pageWidth, pageHeight);
            int width = plan.width, height = plan.height;
            auto result = std::make_unique<Result>();
            result->kind = Result::Thumbnail;
            result->page = index;
            result->revision = thumbRevision;
            result->pageWidth = pageWidth; result->pageHeight = pageHeight;
            result->width = width; result->height = height;
            result->pixels.resize(static_cast<size_t>(width) * height * 4);
            PdfBitmapHandle bitmap(FPDFBitmap_CreateEx(width, height, FPDFBitmap_BGRA, result->pixels.data(), width * 4));
            bool rendered = false;
            if (bitmap) {
                FPDFBitmap_FillRect(bitmap.get(), 0, 0, width, height, 0xffffffff);
                struct PauseContext { PdfWorker* worker; unsigned long long revision; } context{this, thumbRevision};
                IFSDK_PAUSE pause{}; pause.version = 1; pause.user = &context;
                pause.NeedToPauseNow = [](IFSDK_PAUSE* value) -> FPDF_BOOL {
                    auto state = static_cast<PauseContext*>(value->user);
                    return state->worker->cancelled_ || state->revision != state->worker->thumbnailRevision_;
                };
                int state = FPDF_RenderPageBitmap_Start(bitmap.get(), pdfPage.get(), 0, 0, width, height, 0, FPDF_ANNOT, &pause);
                while (state == FPDF_RENDER_TOBECONTINUED && !cancelled_ && thumbRevision == thumbnailRevision_)
                    state = FPDF_RenderPage_Continue(pdfPage.get(), &pause);
                FPDF_RenderPage_Close(pdfPage.get());
                rendered = (state == FPDF_RENDER_DONE);
            }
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
                auto resp = CallEngine(pdfsource::EngineSearch, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                int matchPage = -1, matchIndex = -1;
                RequireReply(in.Pod(matchPage) && in.Pod(matchIndex) && in.Pod(result->pageWidth) && in.Pod(result->pageHeight) && in.Vec(result->boxes));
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
        }, [query, searchRevision](Result& result) {
            result.kind = Result::Search; result.text = query; result.revision = searchRevision;
            result.message = L"No se pudo completar la búsqueda.";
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
                auto resp = CallEngine(pdfsource::EnginePageMatches, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.Vec(result->boxes));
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
        }, [index, query, revision](Result& result) {
            result.kind = Result::SearchHighlights; result.page = index; result.text = query; result.revision = revision;
        });
    }
    void TextGeometry(int page, unsigned long long document) {
        Queue([this, page, document] {
            if (cancelled_ || !HasDoc() || document != document_ || document != wantedDocument_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::Geometry; result->page = page;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(page); req.Pod(rotation_);
                auto resp = CallEngine(pdfsource::EngineTextGeometry, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.Pod(result->copyAllowed) && in.WString(result->message) && in.Vec(result->boxes) && in.Vec(result->chars));
            } else {
                result->copyAllowed = (FPDF_GetDocPermissions(pdf_) & 16) != 0;
                PdfPageHandle pageHandle(LoadPage(page)); auto pdfPage = pageHandle.get();
                PdfTextHandle textHandle(pdfPage ? FPDFText_LoadPage(pdfPage) : nullptr); auto text = textHandle.get();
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
            }
            if (!cancelled_ && document == wantedDocument_) Send(std::move(result));
        }, [page](Result& result) {
            result.kind = Result::Geometry; result.page = page;
            result.message = L"No se pudo leer el texto de la página " + std::to_wstring(page + 1) + L".";
        });
    }
    void CopyText(int firstPage, int firstChar, int lastPage, int lastChar, unsigned long long document, unsigned long long selection) {
        Queue([this, firstPage, firstChar, lastPage, lastChar, document, selection] {
            if (cancelled_ || !HasDoc() || document != document_ || document != wantedDocument_) return;
            auto result = std::make_unique<Result>(); result->kind = Result::Copied; result->revision = selection;
            if (largeMode_) {
                pdflarge::BinWriter req; req.Pod(firstPage); req.Pod(firstChar); req.Pod(lastPage); req.Pod(lastChar); req.Pod(rotation_);
                auto resp = CallEngine(pdfsource::EngineCopyText, req.data);
                pdflarge::BinReader in(resp.data(), resp.size());
                RequireReply(in.WString(result->text) && in.WString(result->message));
            } else if (!(FPDF_GetDocPermissions(pdf_) & 16)) result->message = L"El documento no permite copiar texto con esta contraseña.";
            else {
                for (int i = firstPage; i <= lastPage && !cancelled_ && document == wantedDocument_; ++i) {
                    PdfPageHandle pageHandle(LoadPage(i));
                    PdfTextHandle textHandle(pageHandle ? FPDFText_LoadPage(pageHandle.get()) : nullptr); auto text = textHandle.get();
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
                    if (!result->message.empty()) { result->text.clear(); break; }
                }
            }
            Send(std::move(result));
        }, [selection](Result& result) {
            result.kind = Result::Copied; result.revision = selection; result.message = L"No se pudo copiar el texto seleccionado.";
        });
    }
    void PrintDocument(HDC dc, int first, int last, unsigned long long document) {
        auto job = std::make_shared<PrintJob>();
        job->dc = dc; job->next = first; job->last = last; job->document = document;
        Queue([this, job = std::move(job)] {
            bool ready = !cancelled_ && HasDoc() && job->document == document_ && job->next <= job->last;
            bool printAllowed = largeMode_ ? largePrintAllowed_ : (pdf_ && (FPDF_GetDocPermissions(pdf_) & 4) != 0);
            if (ready && !printAllowed) { FinishPrint(*job, L"El documento no permite imprimir con esta contraseña."); return; }
            try {
                bool ownCopy = ready && OpenPrintSource(*job);
                DOCINFOW info{}; info.cbSize = sizeof(info); info.lpszDocName = L"Chucao PDF Reader";
                if (ready) { job->started = StartDocW(job->dc, &info) > 0; ready = job->started; }
                if (ready && !ownCopy) {
                    // The file was moved, deleted or replaced after opening it. The open
                    // document is still readable: print it now, in one go.
                    for (; ready && job->next <= job->last; ++job->next)
                        ready = !IoCancelled() && (largeMode_ ? PrintLargePage(*source_, job->dc, job->next) :
                            PrintPage(PdfPageHandle(LoadPage(job->next, true)).get(), job->dc));
                    FinishPrintedDocument(*job, ready); return;
                }
            } catch (...) { ready = false; }
            if (ready) QueuePrintPage(job);
            else FinishPrint(*job, PrintFailureText());
        });
    }
};

} // namespace
