#include "pch.h"

#include <list>
#include <regex>
#include <filesystem>
#include <unordered_map>

#include "push-widget.h"
#include "edit-targets-dialog.h"
#include "plugin-support.h"

#include "output-config.h"

#ifdef _WIN32
#include <Windows.h>
#endif

#define ConfigSection "obs-multi-rtmp"

static class GlobalServiceImpl : public GlobalService
{
public:
    bool RunInUIThread(std::function<void()> task) override {
        if (uiThread_ == nullptr)
            return false;
        QMetaObject::invokeMethod(uiThread_, [func = std::move(task)]() {
            func();
        });
        return true;
    }

    QThread* uiThread_ = nullptr;
} s_service;


GlobalService& GetGlobalService() {
    return s_service;
}


class OutputsListWidget : public QListWidget
{
public:
    using QListWidget::QListWidget;

    QSize sizeHint() const override
    {
        QSize hint = QListWidget::sizeHint();
        hint.setHeight(ContentHeight());
        return hint;
    }

    QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        // Item widgets resize themselves to the item rect, so their own size
        // hint changes (e.g. a wrapped message) have to reach the item that
        // hosts them, otherwise the row keeps a stale, taller height.
        if (event->type() == QEvent::LayoutRequest && RefreshItemSizeHints())
            updateGeometry();

        return QListWidget::eventFilter(obj, event);
    }

    bool event(QEvent *event) override
    {
        const bool handled = QListWidget::event(event);

        switch (event->type()) {
        case QEvent::FontChange:
        case QEvent::LayoutRequest:
        case QEvent::PolishRequest:
        case QEvent::Show:
        case QEvent::StyleChange:
            if (RefreshItemSizeHints())
                updateGeometry();
            break;
        default:
            break;
        }

        return handled;
    }

private:
    bool RefreshItemSizeHints()
    {
        bool changed = false;

        for (int i = 0; i < count(); ++i) {
            auto item = this->item(i);
            auto widget = itemWidget(item);
            if (!item || !widget)
                continue;

            auto hint = widget->sizeHint();
            if (item->sizeHint() != hint) {
                item->setSizeHint(hint);
                changed = true;
            }
        }

        return changed;
    }

    int ContentHeight() const
    {
        auto *widget = const_cast<OutputsListWidget *>(this);
        widget->doItemsLayout();

        int totalHeight = frameWidth() * 2;
        const int itemCount = count();
        for (int i = 0; i < itemCount; ++i) {
            totalHeight += sizeHintForRow(i);
        }

        if (itemCount > 1) {
            totalHeight += (itemCount - 1) * spacing();
        }

        return (std::max)(totalHeight, frameWidth() * 2);
    }
};

class PushWidgetItemContainer : public QWidget
{
    PushWidget* pushWidget_ = nullptr;

public:
    explicit PushWidgetItemContainer(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
    }

    void SetPushWidget(PushWidget* pushWidget)
    {
        pushWidget_ = pushWidget;
        pushWidget_->setParent(this);
        layout()->addWidget(pushWidget_);
    }

    PushWidget* GetPushWidget() const
    {
        return pushWidget_;
    }

    QSize sizeHint() const override
    {
        return pushWidget_ ? pushWidget_->sizeHint() : QWidget::sizeHint();
    }

    QSize minimumSizeHint() const override
    {
        return pushWidget_ ? pushWidget_->minimumSizeHint() : QWidget::minimumSizeHint();
    }
};


class MultiOutputWidget : public QWidget
{
public:
    MultiOutputWidget(QWidget* parent = 0)
        : QWidget(parent)
    {
        setWindowTitle(obs_module_text("Title"));

        container_ = new QWidget(&scroll_);
        layout_ = new QVBoxLayout(container_);
        layout_->setAlignment(Qt::AlignmentFlag::AlignTop);
        layout_->setSizeConstraint(QLayout::SetMinAndMaxSize);

        // init widget
        auto editTargetsButton = new QPushButton(obs_module_text("Btn.EditTargets"), container_);
        QObject::connect(editTargetsButton, &QPushButton::clicked, [this]() {
            auto& global = GlobalMultiOutputConfig();
            GlobalEditSnapshot snapshot;
            for (auto widget : GetAllPushWidgets()) {
                if (!widget->IsBusy())
                    continue;

                auto targetId = widget->GetTargetId();
                snapshot.activeTargetIds.insert(targetId);
                auto target = global.FindTarget(targetId);
                if (!target)
                    continue;
                if (target->videoConfig && global.FindVideoConfig(*target->videoConfig))
                    snapshot.activeVideoConfigIds.insert(*target->videoConfig);
                if (target->audioConfig && global.FindAudioConfig(*target->audioConfig))
                    snapshot.activeAudioConfigIds.insert(*target->audioConfig);
            }

            auto result = showEditTargetsDialog(SerializeMultiOutputConfig(global), snapshot, this);
            if (!result.has_value())
                return;

            auto edited = DeserializeMultiOutputConfig(*result);
            if (!edited.has_value())
                return;

            ApplyEditedConfig(std::move(*edited));
        });
        layout_->addWidget(editTargetsButton);

        // start all, stop all
        auto allBtnContainer = new QWidget(this);
        auto allBtnLayout = new QHBoxLayout();
        auto startAllButton = new QPushButton(obs_module_text("Btn.StartAll"), allBtnContainer);
        allBtnLayout->addWidget(startAllButton);
        auto stopAllButton = new QPushButton(obs_module_text("Btn.StopAll"), allBtnContainer);
        allBtnLayout->addWidget(stopAllButton);
        allBtnContainer->setLayout(allBtnLayout);
        layout_->addWidget(allBtnContainer);

        QObject::connect(startAllButton, &QPushButton::clicked, [this]() {
            for (auto x : GetAllPushWidgets())
                x->StartStreaming();
        });
        QObject::connect(stopAllButton, &QPushButton::clicked, [this]() {
            for (auto x : GetAllPushWidgets())
                x->StopStreaming();
        });

        // load and show outputs
        outputsContainer_ = new OutputsListWidget(container_);
        stagingContainer_ = new QWidget(this);
        stagingContainer_->hide();
        outputsContainer_->setDragDropMode(QAbstractItemView::InternalMove);
        outputsContainer_->setSelectionMode(QAbstractItemView::SingleSelection);
        outputsContainer_->setDropIndicatorShown(true);
        outputsContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        outputsContainer_->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
        outputsContainer_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        outputsContainer_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        outputsContainer_->setStyleSheet(
            "QListWidget {"
            "   padding: 0px;"
            "   margin: 0px;"
            "   border: none;"
            "   background: transparent;"
            "}"
            "QListWidget::item:selected, QListWidget::item:active {"
            "   border: none;"
            "   background: transparent;"
            "}"
            "QListWidget::item:hover, QListWidget::item:hover:selected, QListWidget::item:hover:active {"
            "   border: none;"
            "   background: rgba(127, 127, 127, 0.1);"
            "   cursor: move;"
            "}"
        );
        LoadConfig();
        connect(
            outputsContainer_->model(),
            &QAbstractItemModel::rowsMoved,
            this,
            &MultiOutputWidget::OnOutputMoved
        );
        layout_->addWidget(outputsContainer_);

        // About / donate
        {
            auto label = new QLabel(QString::fromUtf8(obs_module_text("About.Text")), container_);
            label->setTextFormat(Qt::RichText);
            label->setTextInteractionFlags(Qt::TextBrowserInteraction);
            label->setOpenExternalLinks(true);
            label->setWordWrap(true);
            layout_->addWidget(label);
        }

        scroll_.setWidgetResizable(true);
        scroll_.setWidget(container_);

        auto fullLayout = new QGridLayout(this);
        fullLayout->setContentsMargins(0, 0, 0, 0);
        fullLayout->setRowStretch(0, 1);
        fullLayout->setColumnStretch(0, 1);
        fullLayout->addWidget(&scroll_, 0, 0);
    }

    std::list<PushWidget*> GetAllPushWidgets()
    {
        std::list<PushWidget*> result;
        std::unordered_set<PushWidget*> seen;
        for (int row = 0; row < outputsContainer_->count(); ++row) {
            auto item = outputsContainer_->item(row);
            if (!item) {
                continue;
            }

            auto itemContainer = dynamic_cast<PushWidgetItemContainer*>(outputsContainer_->itemWidget(item));
            auto pushWidget = itemContainer ? itemContainer->GetPushWidget() : nullptr;
            if (pushWidget && seen.insert(pushWidget).second) {
                result.push_back(pushWidget);
            }
        }
        for (auto pushWidget : stagedWidgets_) {
            if (pushWidget && seen.insert(pushWidget).second)
                result.push_back(pushWidget);
        }
        return result;
    }

    void SaveConfig()
    {
        SaveMultiOutputConfig();
    }

    void OnOutputMoved(
        const QModelIndex &parent,
        int start,
        int end,
        const QModelIndex &destination,
        int row
    )
    {
        // QListWidget uses a single root parent for internal move operations.
        if (parent != destination) {
            return;
        }

        const int count = outputsContainer_->count();
        if (count <= 0 || start < 0 || end < start || row < 0 || row > count) {
            return;
        }

        auto &targets = GlobalMultiOutputConfig().targets;
        std::unordered_map<std::string, OutputTargetConfigPtr> targetById;
        targetById.reserve(targets.size());
        for (auto &target : targets) {
            if (target) {
                targetById.emplace(target->id, target);
            }
        }

        std::remove_reference_t<decltype(targets)> reordered;
        for (int i = 0; i < count; ++i) {
            auto item = outputsContainer_->item(i);
            if (!item) {
                continue;
            }

            auto id = item->data(Qt::UserRole).toString().toStdString();
            auto it = targetById.find(id);
            if (it == targetById.end()) {
                continue;
            }

            reordered.emplace_back(it->second);
            targetById.erase(it);
        }

        // Keep unmatched items in their previous order to avoid accidental loss.
        if (!targetById.empty()) {
            for (auto &target : targets) {
                if (!target) {
                    continue;
                }
                auto it = targetById.find(target->id);
                if (it == targetById.end()) {
                    continue;
                }
                reordered.emplace_back(it->second);
                targetById.erase(it);
            }
        }

        targets.swap(reordered);

        SaveConfig();
        outputsContainer_->clearSelection();
    }

    void LoadConfig()
    {
        for (auto pushWidget : GetAllPushWidgets()) {
            pushWidget->setParent(nullptr);
            delete pushWidget;
        }
        stagedWidgets_.clear();
        outputsContainer_->clear();

        GlobalMultiOutputConfig() = {};
        if (!LoadMultiOutputConfig()) {
            return;
        }

        for(auto x: GlobalMultiOutputConfig().targets)
        {
            AddPushWidget(x->id);
        }
    }

    void ApplyEditedConfig(MultiOutputConfig edited)
    {
        auto& global = GlobalMultiOutputConfig();
        const MultiOutputConfig oldConfig = global;
        const auto oldWidgets = GetAllPushWidgets();
        GlobalConfigUpdateContext updateContext;

        DetachPushWidgets();
        for (auto pushWidget : oldWidgets)
            pushWidget->UpdateConfig(edited, updateContext);

        global = std::move(edited);

        std::unordered_map<std::string, PushWidget*> widgetsById;
        for (auto pushWidget : oldWidgets)
            widgetsById.emplace(pushWidget->GetTargetId(), pushWidget);

        for (const auto& target : global.targets) {
            auto existing = widgetsById.find(target->id);
            if (existing != widgetsById.end()) {
                AttachPushWidget(existing->second);
                widgetsById.erase(existing);
            } else {
                AddPushWidget(target->id);
            }
        }

        std::vector<std::string> failedDeletes;
        const auto remainingWidgets = stagedWidgets_;
        for (auto pushWidget : remainingWidgets) {
            if (!pushWidget->IsBusy()) {
                stagedWidgets_.remove(pushWidget);
                pushWidget->deleteLater();
                continue;
            }

            auto target = pushWidget->GetTargetConfig();
            if (target) {
                global.targets.push_back(target);
                if (target->videoConfig && !global.FindVideoConfig(*target->videoConfig)) {
                    auto videoConfig = oldConfig.FindVideoConfig(*target->videoConfig);
                    if (videoConfig)
                        global.videoConfig.push_back(videoConfig);
                }
                if (target->audioConfig && !global.FindAudioConfig(*target->audioConfig)) {
                    auto audioConfig = oldConfig.FindAudioConfig(*target->audioConfig);
                    if (audioConfig)
                        global.audioConfig.push_back(audioConfig);
                }
                failedDeletes.push_back(target->name);
            }
            AttachPushWidget(pushWidget);
        }

        SaveConfig();

        std::unordered_set<std::string> shownNotices;
        QStringList messages;
        for (const auto& notice : updateContext.notices) {
            if (shownNotices.insert(notice).second)
                messages.push_back(QString::fromUtf8(notice));
        }
        if (!failedDeletes.empty()) {
            messages.push_back(QString::fromUtf8(obs_module_text("Notice.DeleteFailed")));
            for (const auto& name : failedDeletes)
                messages.push_back(QString::fromUtf8(name));
        }
        if (!messages.empty()) {
            QMessageBox(
                QMessageBox::Icon::Information,
                obs_module_text("Notice.Title"),
                messages.join("\n"),
                QMessageBox::StandardButton::Ok,
                this
            ).exec();
        }
    }

private:
    // Main widget of this module's dock
    QWidget* container_ = 0;
    // The layout of the root widget
    QVBoxLayout* layout_ = 0;
    // Scrollable area in case of overflows of content
    QScrollArea scroll_;
    // Widget, that contains output source widgets
    QListWidget* outputsContainer_ = 0;
    QWidget* stagingContainer_ = nullptr;
    std::list<PushWidget*> stagedWidgets_;

    // Targets are added/removed through the "Edit Targets" dialog, which
    // rebuilds the whole list via LoadConfig().
    PushWidget* AddPushWidget(const std::string& targetId)
    {
        auto pushWidget = createPushWidget(targetId, stagingContainer_);
        AttachPushWidget(pushWidget);
        return pushWidget;
    }

    void DetachPushWidgets()
    {
        for (auto pushWidget : GetAllPushWidgets()) {
            if (pushWidget->parentWidget() == stagingContainer_)
                continue;
            pushWidget->setParent(stagingContainer_);
            stagedWidgets_.push_back(pushWidget);
        }
        outputsContainer_->clear();
    }

    void AttachPushWidget(PushWidget* pushWidget)
    {
        if (!pushWidget)
            return;

        stagedWidgets_.remove(pushWidget);
        auto shell = new PushWidgetItemContainer(outputsContainer_->viewport());
        shell->SetPushWidget(pushWidget);

        QListWidgetItem* listItem = new QListWidgetItem();
        listItem->setData(Qt::UserRole, QString::fromStdString(pushWidget->GetTargetId()));
        listItem->setSizeHint(shell->sizeHint());
        outputsContainer_->addItem(listItem);
        outputsContainer_->setItemWidget(listItem, shell);
        shell->installEventFilter(outputsContainer_);
        pushWidget->installEventFilter(outputsContainer_);
    }
};

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-multi-rtmp", "en-US")
OBS_MODULE_AUTHOR("SoraYuki (@sorayukinoyume)")

bool obs_module_load()
{
    auto mainwin = (QMainWindow*)obs_frontend_get_main_window();
    if (mainwin == nullptr)
        return false;
    QMetaObject::invokeMethod(mainwin, []() {
        s_service.uiThread_ = QThread::currentThread();
    });

    auto dock = new MultiOutputWidget();
    dock->setObjectName("obs-multi-rtmp-dock");
    if (!obs_frontend_add_dock_by_id("obs-multi-rtmp-dock", obs_module_text("Title"), dock))
    {
        delete dock;
        return false;
    }

    obs_hotkey_register_frontend(
        "obs-multi-rtmp.start_all",
        obs_module_text("Hotkey.StartAllTargets"),
        [](void* private_data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);
            if (!pressed || !dock)
                return;
            for (auto x : dock->GetAllPushWidgets())
                x->StartStreaming();
        },
        dock
    );
    obs_hotkey_register_frontend(
        "obs-multi-rtmp.stop_all",
        obs_module_text("Hotkey.StopAllTargets"),
        [](void* private_data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);
            if (!pressed || !dock)
                return;
            for (auto x : dock->GetAllPushWidgets())
                x->StopStreaming();
        },
        dock
    );

    blog(LOG_INFO, TAG "version: %s by SoraYuki https://github.com/sorayuki/obs-multi-rtmp/", PLUGIN_VERSION);

    obs_frontend_add_event_callback(
        [](enum obs_frontend_event event, void *private_data) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);

            for(auto x: dock->GetAllPushWidgets())
                x->OnOBSEvent(event);

            if (event == obs_frontend_event::OBS_FRONTEND_EVENT_EXIT)
            {   
                dock->SaveConfig();
            }
            else if (event == obs_frontend_event::OBS_FRONTEND_EVENT_PROFILE_CHANGED)
            {
                dock->LoadConfig();
            }
        }, dock
    );

    return true;
}

const char *obs_module_description(void)
{
    return obs_module_text("Description");
}
