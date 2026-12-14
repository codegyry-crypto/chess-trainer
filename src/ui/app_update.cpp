#include "training/update.h"
#include "ui/app.h"
#include "ui/ui.h"

namespace ui {

void App::startUpdateCheck() {
    updateTag_.clear();
    updateChecked_ = false;
    updateCheck_ = std::async(std::launch::async, update::latestTag);
}

void App::pollUpdateCheck() {
    if (!updateCheck_.valid() || updateCheck_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    const std::string tag = updateCheck_.get();
    updateChecked_ = true;
    if (update::isNewer(tag, CHESS_VERSION)) updateTag_ = tag;
    if (manualUpdateCheck_) {
        if (tag.empty()) toast("Не удалось проверить обновления. Проверь подключение к интернету.");
        else if (updateTag_.empty()) toast("У тебя последняя версия " CHESS_VERSION);
        else toast("Доступно обновление " + updateTag_ + " — кнопка «Обновить» на главном экране");
    }
    manualUpdateCheck_ = false;
}

bool App::drawUpdateBanner(Rectangle r) {
    if (settings_.checkUpdates && !updateChecked_ && !updateCheck_.valid()) startUpdateCheck();
    pollUpdateCheck();
    if (updateTag_.empty()) return false;

    const Theme& t = theme();
    const auto file = std::filesystem::temp_directory_path() / ("ChessTrainer-Setup-" + updateTag_ + ".exe");
    roundRect(r, 13, mix(t.panel, t.accent, 0.075f));
    roundRectLines(r, 13, 1, t.accent);
    const Vector2 arrow{r.x+25, r.y+r.height/2};
    DrawCircleV(arrow, 15, mix(t.panel,t.accent,0.16f));
    DrawLineEx({arrow.x,arrow.y+6},{arrow.x,arrow.y-6},2,t.accent);
    for (float dx : {-6.0f,6.0f})
        DrawLineEx({arrow.x,arrow.y-7},{arrow.x+dx,arrow.y-1},2,t.accent);
    const Rectangle btn{r.x + r.width - 128, r.y + 5, 120, r.height - 10};
    const float ty = r.y + (r.height - 17) / 2;
    if (updateDownload_.valid()) {
        if (updateDownload_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            const int64_t done = updateProgress_.done, total = updateProgress_.total;
            text(fitLabel("Скачиваю " + updateTag_ + "…", r.width-188, 17), {r.x + 48, ty}, 17, t.text);
            const Rectangle bar{btn.x, r.y + r.height / 2 - 4, btn.width, 8};
            roundRect(bar, 4, mix(t.bg, t.text, 0.08f));
            if (total > 0) roundRect({bar.x, bar.y, std::max(8.0f, bar.width * done / total), bar.height}, 4, t.accent);
            return true;
        }
        if (updateDownload_.get() && update::runInstaller(file)) quit_ = true;
        else toast("Не получилось скачать обновление. Проверь интернет и попробуй ещё раз");
    }
    text(fitLabel("Новая версия " + updateTag_, r.width-188, 17, true), {r.x + 48, ty}, 17, t.text, true);
    if (button(btn, "Обновить", Style::Primary, true, 16)) {
        updateProgress_.cancel = false;
        updateDownload_ = std::async(std::launch::async, [this, file, tag = updateTag_] {
            return update::downloadInstaller(tag, file, updateProgress_);
        });
    }
    return true;
}

}
