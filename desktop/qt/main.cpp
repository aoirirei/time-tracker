#include <QtWidgets>
#include <QtNetwork>
#include <functional>
#include <memory>

using Done = std::function<void(bool, QJsonValue)>;
static QString str(QJsonObject o, const char *k) { return o[k].toString(); }
static QString formatDuration(qint64 s) { s=qMax<qint64>(0,s); return QString("%1:%2:%3").arg(s/3600,2,10,QChar('0')).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0')); }
static QDateTime timestamp(QString s) { return QDateTime::fromString(s, Qt::ISODateWithMs); }
static QString moscow(QString s) { return s.isEmpty() ? "В работе" : timestamp(s).toTimeZone(QTimeZone("Europe/Moscow")).toString("dd.MM.yyyy HH:mm:ss"); }

static void applyTheme(QApplication &app) {
    app.setStyle("Fusion");
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#eef2f6"));
    palette.setColor(QPalette::WindowText, QColor("#172638"));
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::AlternateBase, QColor("#f5f8fb"));
    palette.setColor(QPalette::Text, QColor("#172638"));
    palette.setColor(QPalette::Button, QColor("#e6edf4"));
    palette.setColor(QPalette::ButtonText, QColor("#172638"));
    palette.setColor(QPalette::PlaceholderText, QColor("#52667d"));
    palette.setColor(QPalette::ToolTipBase, QColor("#172638"));
    palette.setColor(QPalette::ToolTipText, Qt::white);
    palette.setColor(QPalette::Highlight, QColor("#235ca6"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, QColor("#52667d"));
    app.setPalette(palette);
    app.setStyleSheet(R"(
        QWidget { font-size: 14px; }
        QMainWindow, QDialog { background: #eef2f6; }
        QLabel#brand { color: #172638; font-size: 30px; font-weight: bold; }
        QLabel#caption { color: #465c74; }
        QFrame#authCard { background: #ffffff; border: 1px solid #c5d2e0; border-radius: 16px; }
        QFrame#timerCard { background: #142a44; border-radius: 14px; }
        QLabel#timerState { color: #a9c5e1; font-weight: bold; }
        QLabel#timerTask { color: #ffffff; }
        QLabel#clock { color: #ffffff; font-size: 34px; font-weight: bold; }
        QPushButton {
            background: #ffffff; color: #172638; border: 1px solid #aebed0;
            border-radius: 7px; padding: 8px 13px;
        }
        QPushButton:hover { background: #e6eff9; border-color: #708cae; }
        QPushButton:pressed { background: #d7e5f4; }
        QPushButton[primary="true"] { background: #235ca6; color: #ffffff; border-color: #235ca6; font-weight: bold; }
        QPushButton[primary="true"]:hover { background: #194b8e; }
        QPushButton[primary="true"]:pressed { background: #153f78; }
        QPushButton:disabled, QPushButton[primary="true"]:disabled {
            background: #e6edf4; color: #52667d; border-color: #c5d2e0;
        }
        QLineEdit, QComboBox, QDateTimeEdit {
            background: #ffffff; color: #172638; border: 1px solid #aebed0;
            border-radius: 7px; min-height: 34px; padding-left: 9px;
        }
        QLineEdit { padding-right: 9px; }
        QComboBox { padding-right: 24px; }
        QComboBox::drop-down { width: 24px; border: none; }
        QComboBox QAbstractItemView { background: #ffffff; color: #172638; selection-background-color: #235ca6; selection-color: #ffffff; }
        QPushButton:focus, QLineEdit:focus, QComboBox:focus, QDateTimeEdit:focus { border: 1px solid #235ca6; }
        QPushButton[primary="true"]:focus { border: 1px solid #142a44; }
        QTabWidget::pane { background: #ffffff; border: 1px solid #c5d2e0; border-radius: 8px; }
        QTabBar::tab {
            color: #465c74; background: #e1e9f2; padding: 10px 22px;
            margin-right: 4px; border-top-left-radius: 7px; border-top-right-radius: 7px;
            border-bottom: 3px solid transparent;
        }
        QTabBar::tab:hover { background: #d5e4f4; }
        QTabBar::tab:selected { background: #ffffff; color: #194b8e; border-bottom-color: #235ca6; }
        QTableWidget {
            background: #ffffff; alternate-background-color: #f5f8fb; color: #172638;
            border: 1px solid #c5d2e0; border-radius: 6px;
            selection-background-color: #235ca6; selection-color: #ffffff;
        }
        QTableWidget::item { padding: 4px 10px; }
        QHeaderView::section {
            background: #e6edf4; color: #283e57; border: none;
            border-bottom: 1px solid #c5d2e0; padding: 10px; font-weight: bold;
        }
    )");
}

class Window : public QMainWindow {
    friend class UiSmokeTest;
    QNetworkAccessManager net;
    QString base, token;
    int epoch=0, offset=0, reportRequest=0, historyRequest=0;
    bool loading=false;
    QJsonArray projects, tasks, history;
    QJsonObject active, report;
    QStackedWidget *stack;
    QWidget *workspace;
    QTabWidget *tabs;
    QTableWidget *projectTable, *taskTable, *historyTable, *reportTable;
    QComboBox *projectFilter, *group, *reportProject;
    QLineEdit *query;
    QDateEdit *from, *to;
    QLabel *clock, *timerState, *timerTask, *status, *pageLabel, *total;
    QPushButton *next, *prev;
    QTimer ticker;
    QJsonObject selected(QTableWidget *t) const {
        int row=t->currentRow(); return row<0 || !t->item(row,0) ? QJsonObject{} : t->item(row,0)->data(Qt::UserRole).toJsonObject();
    }
    void message(QString text) { QMessageBox::warning(this,"Минута",text); }
    void api(QString method, QString path, QJsonObject body, QObject *owner, Done done) {
        QNetworkRequest req{QUrl(base+path)}; req.setTransferTimeout(15000);
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        if(!token.isEmpty()) req.setRawHeader("Authorization", "Bearer "+token.toUtf8());
        auto *r=net.sendCustomRequest(req,method.toUtf8(),body.isEmpty()?QByteArray():QJsonDocument(body).toJson());
        int current=epoch;
        connect(r,&QNetworkReply::finished,r,&QObject::deleteLater);
        connect(r,&QNetworkReply::finished,owner,[=, this] {
            if(current!=epoch) return;
            auto bytes=r->readAll(); QJsonParseError parse;
            // Wrapping permits the API's top-level null response for an inactive timer.
            auto doc=QJsonDocument::fromJson("["+bytes+"]",&parse);
            QJsonValue value=doc.array().isEmpty()?QJsonValue():doc.array().first();
            int code=r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if(r->error()!=QNetworkReply::NoError) {
                QString error=value.toObject()["error"].toString();
                if(error.isEmpty()) error="Нет связи с API или запрос завершился ошибкой.\n"+r->errorString();
                done(false,{});
                if(code==401 && !token.isEmpty()) logout();
                message(code==401?"Войдите снова: сессия истекла или данные входа неверны.":error); return;
            }
            if(code!=204 && parse.error!=QJsonParseError::NoError) { done(false,{}); message("Некорректный ответ API"); return; }
            done(true,value);
        });
    }
    void logout() {
        ++epoch; token.clear(); projects={}; tasks={}; history={}; active={}; report={}; loading=false;
        for(auto *d:findChildren<QDialog*>()) d->reject();
        workspace->setEnabled(true); stack->setCurrentIndex(0); tick();
        for(auto *t:{projectTable,taskTable,historyTable,reportTable}) t->setRowCount(0);
    }
    QTableWidget *table(QStringList heads, QVBoxLayout *layout) {
        auto *t=new QTableWidget; t->setColumnCount(heads.size()); t->setHorizontalHeaderLabels(heads);
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); t->verticalHeader()->hide();
        t->setSelectionBehavior(QAbstractItemView::SelectRows); t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers); t->setAlternatingRowColors(true);
        t->setShowGrid(false);
        t->verticalHeader()->setDefaultSectionSize(38);
        t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        layout->addWidget(t); return t;
    }
    void row(QTableWidget *t, QStringList values, QJsonObject data) {
        int r=t->rowCount(); t->insertRow(r);
        for(int c=0;c<values.size();++c) { auto *i=new QTableWidgetItem(values[c]); i->setData(Qt::UserRole,data); t->setItem(r,c,i); }
    }
    QPushButton *button(QHBoxLayout *layout, QString label, std::function<void()> fn, bool primary = false) {
        auto *b=new QPushButton(label);
        b->setProperty("primary", primary); layout->addWidget(b); connect(b,&QPushButton::clicked,this,fn); return b;
    }
    QJsonObject task(QString id) const { for(auto v:tasks) if(str(v.toObject(),"id")==id) return v.toObject(); return {}; }
    QString projectName(QString id) const { for(auto v:projects) if(str(v.toObject(),"id")==id) return str(v.toObject(),"name"); return {}; }
    void taskRows() {
        taskTable->setRowCount(0);
        for(auto v:tasks) { auto t=v.toObject();
            if(!projectFilter->currentData().toString().isEmpty() && str(t,"project_id")!=projectFilter->currentData().toString()) continue;
            if(!str(t,"title").contains(query->text(),Qt::CaseInsensitive)) continue;
            QString state=t["is_completed"].toBool()?"Завершена":str(active,"task_id")==str(t,"id")?"Работает":t["is_paused"].toBool()?"Пауза":"Готова к запуску";
            row(taskTable,{str(t,"title"),projectName(str(t,"project_id")),state},t);
        }
    }
    void render() {
        projectTable->setRowCount(0);
        QString filter=projectFilter->currentData().toString(), rp=reportProject->currentData().toString();
        QSignalBlocker blocker(projectFilter); projectFilter->clear(); reportProject->clear();
        projectFilter->addItem("Все проекты",""); reportProject->addItem("Все проекты","");
        for(auto v:projects) { auto p=v.toObject(); row(projectTable,{str(p,"name"),p["is_completed"].toBool()?"Завершён":"В работе"},p);
            projectFilter->addItem(str(p,"name"),str(p,"id")); reportProject->addItem(str(p,"name"),str(p,"id")); }
        projectFilter->setCurrentIndex(qMax(0,projectFilter->findData(filter))); reportProject->setCurrentIndex(qMax(0,reportProject->findData(rp)));
        taskRows(); tick();
    }
    void loadTasks(int index, Done done) {
        if(index>=projects.size()) { done(true,{}); return; }
        api("GET","/projects/"+str(projects[index].toObject(),"id")+"/tasks",{},this,[=, this](bool ok,QJsonValue v) {
            if(!ok) { done(false,{}); return; } for(auto t:v.toArray()) tasks.append(t); loadTasks(index+1,done);
        });
    }
    void refresh() {
        if(loading || token.isEmpty()) return; loading=true; workspace->setEnabled(false); status->setText("Обновление…");
        auto finish=[this](bool ok) { loading=false; workspace->setEnabled(true); status->setText(ok?"Данные обновлены":"Не удалось обновить. Нажмите «Обновить»."); };
        api("GET","/projects",{},this,[=, this](bool ok,QJsonValue v) {
            if(!ok){finish(false);return;} projects=v.toArray();
            api("GET","/time-entries/active",{},this,[=, this](bool ok,QJsonValue v) {
                if(!ok){finish(false);return;} active=v.toObject(); tasks={};
                loadTasks(0,[=, this](bool ok,QJsonValue) { if(ok) render(); finish(ok); if(ok) loadPage(); });
            });
        });
    }
    void tick() {
        const bool running = !active.isEmpty();
        const auto title = str(task(str(active, "task_id")), "title");
        timerState->setText(running ? "Таймер работает" : "Таймер остановлен");
        timerTask->setText(running ? (title.isEmpty() ? QString("Текущая задача") : title)
                                   : QString("Выберите задачу, чтобы начать отсчёт."));
        clock->setText(running ? formatDuration(timestamp(str(active, "started_at")).secsTo(QDateTime::currentDateTimeUtc()))
                               : QString("00:00:00"));
    }
    void loadPage() {
        if(token.isEmpty() || loading) return;
        if(tabs->currentIndex()==2) loadHistory();
        if(tabs->currentIndex()==3) loadReport();
    }
    void loadHistory() {
        const int wanted=offset, serial=++historyRequest;
        api("GET",QString("/time-entries?limit=25&offset=%1").arg(offset),{},this,[=, this](bool ok,QJsonValue v) {
            if(!ok || wanted!=offset || serial!=historyRequest) return; history=v.toArray(); historyTable->setRowCount(0);
            for(auto value:history) {auto e=value.toObject(); row(historyTable,{str(task(str(e,"task_id")),"title"),moscow(str(e,"started_at")),moscow(str(e,"ended_at")),formatDuration(timestamp(str(e,"started_at")).secsTo(e["ended_at"].isNull()?QDateTime::currentDateTimeUtc():timestamp(str(e,"ended_at"))))},e);}
            pageLabel->setText(QString("Страница %1 · время по Москве").arg(offset/25+1)); prev->setEnabled(offset>0); next->setEnabled(history.size()==25);
        });
    }
    void loadReport() {
        if(from->date()>to->date()){message("Начало периода должно быть раньше окончания.");return;}
        int serial=++reportRequest;
        QUrlQuery q; q.addQueryItem("from",from->date().toString(Qt::ISODate)); q.addQueryItem("to",to->date().toString(Qt::ISODate)); q.addQueryItem("group_by",group->currentData().toString());
        if(!reportProject->currentData().toString().isEmpty()) q.addQueryItem("project_id",reportProject->currentData().toString());
        api("GET","/reports?"+q.toString(QUrl::FullyEncoded),{},this,[=, this](bool ok,QJsonValue v) {
            if(!ok || serial!=reportRequest)return; report=v.toObject(); reportTable->setRowCount(0);
            total->setText("Всего: "+formatDuration(report["total_seconds"].toInteger())+" · Europe/Moscow · "+str(report,"from")+" — "+str(report,"to"));
            for(auto value:report["items"].toArray()) { auto i=value.toObject(); QString name=str(i,"project_name"); if(name.isEmpty()) name=str(i,"task_title"); if(name.isEmpty()) name=str(i,"date"); row(reportTable,{name,formatDuration(i["duration_seconds"].toInteger())},i); }
        });
    }
    void mutate(QString method, QString path,QJsonObject body) {
        if(loading)return; loading=true; workspace->setEnabled(false);
        api(method,path,body,this,[this](bool ok,QJsonValue) {loading=false;workspace->setEnabled(true);if(ok)refresh();});
    }
    void timer(QString operation) {
        auto t=selected(taskTable); if(t.isEmpty()){message("Выберите задачу во вкладке «Задачи».");return;}
        if(operation=="start" && t["is_paused"].toBool()) operation="resume";
        mutate("POST","/time-entries/"+operation,{{"task_id",t["id"]}});
    }
    void remove(QString path,QDialog *dialog) {
        if(QMessageBox::question(dialog,"Удалить?","Удалить запись? Это действие нельзя отменить.")!=QMessageBox::Yes)return;
        dialog->setEnabled(false);
        api("DELETE",path,{},dialog,[=, this](bool ok,QJsonValue){dialog->setEnabled(true);if(ok){dialog->accept();refresh();}});
    }
    void edit(bool isTask, bool existing) {
        auto data=existing?selected(isTask?taskTable:projectTable):QJsonObject{};
        if(existing&&data.isEmpty()){message("Выберите запись.");return;}
        if(isTask&&!existing&&projects.isEmpty()){message("Сначала создайте проект.");return;}
        auto *d=new QDialog(this);d->setAttribute(Qt::WA_DeleteOnClose);d->setWindowTitle(isTask?"Задача":"Проект"); d->setMinimumWidth(450);
        auto *f=new QFormLayout(d); auto *name=new QLineEdit(str(data,isTask?"title":"name"),d); name->setMaxLength(200); f->addRow("Название",name);
        QCheckBox *complete = nullptr;
        if (existing) {
            complete = new QCheckBox("Завершено", d);
            complete->setChecked(data["is_completed"].toBool());
            f->addRow(complete);
        }
        QComboBox *project = nullptr;
        if (isTask && !existing) {
            project = new QComboBox(d);
            for (auto v : projects)
                project->addItem(str(v.toObject(), "name"), v.toObject()["id"].toString());
            f->addRow("Проект", project);
        }
        auto *b=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,d);f->addRow(b);
        b->button(QDialogButtonBox::Save)->setText("Сохранить");
        b->button(QDialogButtonBox::Cancel)->setText("Отмена");
        connect(b,&QDialogButtonBox::rejected,d,&QDialog::reject);
        QString path=existing?(isTask?"/tasks/":"/projects/")+str(data,"id"):"/projects";
        if(existing){auto *del=b->addButton("Удалить",QDialogButtonBox::DestructiveRole);connect(del,&QPushButton::clicked,d,[=, this]{remove(path,d);});}
        connect(b,&QDialogButtonBox::accepted,d,[=, this]{
            if(name->text().trimmed().isEmpty()){message("Введите название.");return;}
            QJsonObject body{{isTask?"title":"name",name->text().trimmed()}};if(existing)body["is_completed"]=complete->isChecked();
            QString endpoint=isTask&&!existing?"/projects/"+project->currentData().toString()+"/tasks":path;
            d->setEnabled(false);api(existing?"PATCH":"POST",endpoint,body,d,[=, this](bool ok,QJsonValue){d->setEnabled(true);if(ok){d->accept();refresh();}});
        });d->open();
    }
    void editEntry(bool existing) {
        auto e=existing?selected(historyTable):QJsonObject{};
        if(existing&&(e.isEmpty()||e["ended_at"].isNull())){message("Выберите закрытый интервал. Активный таймер сначала остановите.");return;}
        auto *d=new QDialog(this); d->setAttribute(Qt::WA_DeleteOnClose); d->setWindowTitle("Рабочий интервал"); auto *f=new QFormLayout(d);
        auto *choice=new QComboBox(d);for(auto v:tasks){auto t=v.toObject();if(!t["is_completed"].toBool())choice->addItem(str(t,"title")+" · "+projectName(str(t,"project_id")),t["id"].toString());}
        if(!existing&&choice->count()==0){d->deleteLater();message("Сначала создайте незавершённую задачу.");return;}
        if(!existing)f->addRow("Задача",choice);
        else choice->hide();
        f->addRow(new QLabel("Время в часовом поясе устройства: "+QString::fromUtf8(QTimeZone::systemTimeZoneId()),d));
        auto *start=new QDateTimeEdit(existing?timestamp(str(e,"started_at")).toLocalTime():QDateTime::currentDateTime().addSecs(-3600),d);
        auto *end=new QDateTimeEdit(existing?timestamp(str(e,"ended_at")).toLocalTime():QDateTime::currentDateTime(),d);
        for(auto *field:{start,end}){field->setDisplayFormat("dd.MM.yyyy HH:mm:ss");field->setCalendarPopup(true);}
        f->addRow("Начало",start);f->addRow("Окончание",end);
        auto *b=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,d);f->addRow(b);connect(b,&QDialogButtonBox::rejected,d,&QDialog::reject);
        b->button(QDialogButtonBox::Save)->setText("Сохранить");
        b->button(QDialogButtonBox::Cancel)->setText("Отмена");
        QString path=existing?"/time-entries/"+str(e,"id"):"/time-entries";
        if(existing){auto *del=b->addButton("Удалить",QDialogButtonBox::DestructiveRole);connect(del,&QPushButton::clicked,d,[=, this]{remove(path,d);});}
        connect(b,&QDialogButtonBox::accepted,d,[=, this]{
            if(start->dateTime()>=end->dateTime()||end->dateTime()>QDateTime::currentDateTime()){message("Окончание должно быть позже начала и не в будущем.");return;}
            QJsonObject body{{"started_at",start->dateTime().toUTC().toString(Qt::ISODateWithMs)},{"ended_at",end->dateTime().toUTC().toString(Qt::ISODateWithMs)}};
            if(!existing)body["task_id"]=choice->currentData().toString();
            d->setEnabled(false);api(existing?"PATCH":"POST",path,body,d,[=, this](bool ok,QJsonValue){d->setEnabled(true);if(ok){d->accept();refresh();}});
        });d->open();
    }
    void csv() {
        if(report.isEmpty()){message("Сначала сформируйте отчёт.");return;}
        QString path=QFileDialog::getSaveFileName(this,"Сохранить отчёт","report-"+str(report,"from")+".csv","CSV (*.csv)");if(path.isEmpty())return;
        auto cell=[](QString s){if(!s.isEmpty()&&QString("=+-@\t\r\n").contains(s.front()))s.prepend('\'');s.replace('"',"\"\"");return '"'+s+'"';};
        QString out=QString(QChar(0xfeff))+"Группа;Секунды;Длительность\r\n";
        for(auto v:report["items"].toArray()){auto i=v.toObject();QString name=str(i,"project_name");if(name.isEmpty())name=str(i,"task_title");if(name.isEmpty())name=str(i,"date");out+=cell(name)+";"+QString::number(i["duration_seconds"].toInteger())+";"+formatDuration(i["duration_seconds"].toInteger())+"\r\n";}
        QSaveFile file(path);auto bytes=out.toUtf8();if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())message("Не удалось сохранить файл: "+file.errorString());
    }
    QWidget *auth() {
        auto *page = new QWidget;
        auto *outer = new QVBoxLayout(page);
        outer->setContentsMargins(24, 24, 24, 24);
        outer->addStretch();
        auto *form = new QFrame;
        form->setObjectName("authCard");
        form->setFixedWidth(420);
        auto *card = new QVBoxLayout(form);
        card->setContentsMargins(28, 26, 28, 28);
        card->setSpacing(12);
        auto *title = new QLabel("Минута");
        title->setObjectName("brand");
        card->addWidget(title);
        auto *caption = new QLabel("Войдите или создайте аккаунт");
        caption->setObjectName("caption");
        card->addWidget(caption);
        auto *f = new QFormLayout;
        f->setSpacing(10);
        f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        card->addLayout(f);
        auto *name=new QLineEdit;name->setPlaceholderText("Имя для регистрации");name->setMaxLength(100);
        auto *email=new QLineEdit;email->setPlaceholderText("you@example.com");auto *password=new QLineEdit;password->setEchoMode(QLineEdit::Password);
        f->addRow("Имя",name);f->addRow("Почта",email);f->addRow("Пароль",password);
        auto *nameLabel = f->labelForField(name);
        auto setRegistration = [=](bool registration) {
            nameLabel->setVisible(registration);
            name->setVisible(registration);
            caption->setText(registration ? "Создайте аккаунт" : "Войдите или создайте аккаунт");
        };
        setRegistration(false);
        auto *buttons=new QHBoxLayout;f->addRow(buttons);
        auto submit=[=, this](bool registration){
            if(email->text().trimmed().isEmpty()||password->text().isEmpty()){message("Введите почту и пароль.");return;}
            QJsonObject body{{"email",email->text().trimmed()},{"password",password->text()}};if(registration&&!name->text().trimmed().isEmpty())body["name"]=name->text().trimmed();
            form->setEnabled(false);api("POST",registration?"/auth/register":"/auth/login",body,page,[=, this](bool ok,QJsonValue v){form->setEnabled(true);if(!ok)return;token=v.toObject()["access_token"].toString();password->clear();name->clear();setRegistration(false);offset=0;stack->setCurrentWidget(workspace);refresh();});
        };
        auto *login = button(buttons,"Войти",[=] {
            if (name->isHidden()) submit(false);
            else setRegistration(false);
        }, true);
        auto *registerButton = button(buttons,"Зарегистрироваться",[=] {
            if (name->isHidden()) {
                setRegistration(true);
                name->setFocus();
            } else {
                submit(true);
            }
        });
        connect(password,&QLineEdit::returnPressed,this,[=] {
            if (name->isHidden()) login->click();
            else registerButton->click();
        });
        outer->addWidget(form,0,Qt::AlignHCenter);outer->addStretch();return page;
    }
public:
    explicit Window(QString url):base(url) {
        while(base.endsWith('/'))base.chop(1);
        setWindowTitle("Минута");resize(1180,780);stack=new QStackedWidget(this);setCentralWidget(stack);
        workspace=new QWidget;auto *layout=new QVBoxLayout(workspace);layout->setContentsMargins(24,24,24,24);layout->setSpacing(14);
        auto *top=new QHBoxLayout;auto *brand=new QLabel("Минута");brand->setObjectName("brand");top->addWidget(brand);top->addStretch();button(top,"Обновить",[this]{refresh();});button(top,"Выйти",[this]{logout();});layout->addLayout(top);
        auto *timerCard = new QFrame;
        timerCard->setObjectName("timerCard");
        auto *timerLayout = new QHBoxLayout(timerCard);
        timerLayout->setContentsMargins(20, 16, 20, 16);
        auto *timerInfo = new QVBoxLayout;
        timerState = new QLabel;
        timerState->setObjectName("timerState");
        timerTask = new QLabel;
        timerTask->setObjectName("timerTask");
        timerTask->setTextFormat(Qt::PlainText);
        timerTask->setWordWrap(true);
        timerInfo->addWidget(timerState);
        timerInfo->addWidget(timerTask);
        timerLayout->addLayout(timerInfo, 1);
        clock = new QLabel;
        clock->setObjectName("clock");
        clock->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        timerLayout->addWidget(clock);
        layout->addWidget(timerCard);
        tick();

        tabs = new QTabWidget;
        layout->addWidget(tabs, 1);
        auto page = [&](QString title) {
            auto *p = new QWidget;
            auto *l = new QVBoxLayout(p);
            l->setContentsMargins(16, 16, 16, 16);
            l->setSpacing(12);
            tabs->addTab(p, title);
            return l;
        };
        auto *p=page("Проекты");auto *tools=new QHBoxLayout;button(tools,"Новый проект",[this]{edit(false,false);}, true);button(tools,"Изменить / удалить",[this]{edit(false,true);});p->addLayout(tools);projectTable=table({"Проект","Статус"},p);
        auto *t=page("Задачи");auto *filters=new QHBoxLayout;projectFilter=new QComboBox;query=new QLineEdit;query->setPlaceholderText("Найти задачу…");filters->addWidget(projectFilter);filters->addWidget(query);t->addLayout(filters);
        tools=new QHBoxLayout;button(tools,"Новая задача",[this]{edit(true,false);}, true);button(tools,"Изменить / удалить",[this]{edit(true,true);});button(tools,"Начать / продолжить",[this]{timer("start");}, true);button(tools,"Пауза",[this]{timer("pause");});button(tools,"Стоп",[this]{timer("stop");});t->addLayout(tools);taskTable=table({"Задача","Проект","Состояние"},t);
        auto *h=page("История");tools=new QHBoxLayout;button(tools,"Добавить время",[this]{editEntry(false);}, true);button(tools,"Изменить / удалить",[this]{editEntry(true);});h->addLayout(tools);historyTable=table({"Задача","Начало (Москва)","Окончание (Москва)","Длительность"},h);
        tools=new QHBoxLayout;prev=button(tools,"← Назад",[this]{offset=qMax(0,offset-25);loadHistory();});pageLabel=new QLabel;tools->addWidget(pageLabel);next=button(tools,"Далее →",[this]{offset+=25;loadHistory();});h->addLayout(tools);
        auto *r=page("Отчёты");tools=new QHBoxLayout;
        QDate today=QDateTime::currentDateTimeUtc().toTimeZone(QTimeZone("Europe/Moscow")).date();from=new QDateEdit(today.addDays(-6));to=new QDateEdit(today);for(auto *d:{from,to}){d->setCalendarPopup(true);d->setDisplayFormat("dd.MM.yyyy");tools->addWidget(d);}
        group=new QComboBox;group->addItem("По проектам","project");group->addItem("По задачам","task");group->addItem("По дням","day");tools->addWidget(group);reportProject=new QComboBox;tools->addWidget(reportProject);button(tools,"Показать",[this]{loadReport();}, true);button(tools,"CSV",[this]{csv();});r->addLayout(tools);total=new QLabel;r->addWidget(total);reportTable=table({"Группа","Длительность"},r);
        status=new QLabel("API: "+base);status->setObjectName("caption");layout->addWidget(status);
        stack->addWidget(auth());stack->addWidget(workspace);
        connect(projectFilter,&QComboBox::currentIndexChanged,this,[this]{taskRows();});connect(query,&QLineEdit::textChanged,this,[this]{taskRows();});connect(tabs,&QTabWidget::currentChanged,this,[this]{loadPage();});
        connect(&ticker,&QTimer::timeout,this,[this]{if(!token.isEmpty())tick();});ticker.start(1000);
        if(QCoreApplication::arguments().contains("--smoke-test"))QTimer::singleShot(100,this,[]{QCoreApplication::quit();});
    }
};
int main(int argc,char **argv) {
    const QString bundledPlugins=QFileInfo(QString::fromLocal8Bit(argv[0])).absoluteDir().absoluteFilePath("../PlugIns");
    if(QDir(bundledPlugins).exists())QCoreApplication::addLibraryPath(bundledPlugins);
    QApplication app(argc,argv);app.setApplicationName("Минута");app.setOrganizationName("TimeTracker");
    applyTheme(app);
    QString url=qEnvironmentVariable("TRACKER_API_URL");
    if(url.isEmpty()){QFile config(QCoreApplication::applicationDirPath()+"/../Resources/api-url.txt");if(config.open(QIODevice::ReadOnly))url=QString::fromUtf8(config.readAll()).trimmed();}
    if(url.isEmpty())url="http://127.0.0.1:8080";
#ifdef MINUTA_DOCKER_DESKTOP
    url = "http://api:8080";
#else
    QUrl parsed(url);if(parsed.scheme()!="http" || !(parsed.host()=="localhost"||parsed.host()=="127.0.0.1"||parsed.host()=="::1") || !parsed.userInfo().isEmpty()) {QMessageBox::critical(nullptr,"Адрес API","Используйте локальный HTTP API, например http://127.0.0.1:8080");return 1;}
#endif
    Window window(url);window.show();return app.exec();
}
