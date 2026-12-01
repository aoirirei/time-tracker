#define main minuta_application_main
#include "main.cpp"
#undef main
#include <QtTest>
class UiSmokeTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { applyTheme(*qApp); }

    void workflows() {
        Window w(qEnvironmentVariable("TRACKER_API_URL")); w.show();
        auto *auth=w.stack->widget(0); auto fields=auth->findChildren<QLineEdit*>();
        QCOMPARE(fields.size(),3);
        auto *name = fields[0];
        auto *nameLabel = auth->findChild<QFormLayout*>()->labelForField(name);
        QVERIFY(name->isHidden());
        QVERIFY(nameLabel->isHidden());
        for(auto *b:auth->findChildren<QPushButton*>())if(b->text()=="Зарегистрироваться")b->click();
        QVERIFY(name->isVisible());
        QVERIFY(nameLabel->isVisible());
        for(auto *b:auth->findChildren<QPushButton*>())if(b->text()=="Войти")b->click();
        QVERIFY(name->isHidden());
        QVERIFY(nameLabel->isHidden());
        fields[1]->setText("qt@example.test");fields[2]->setText("test-password");
        for(auto *b:auth->findChildren<QPushButton*>())if(b->text()=="Войти")b->click();
        QTRY_VERIFY_WITH_TIMEOUT(!w.token.isEmpty()&&!w.loading,5000);
        auto save=[&w] {auto dialogs=w.findChildren<QDialog*>();QVERIFY(!dialogs.isEmpty());auto *d=dialogs.last();auto *b=d->findChild<QDialogButtonBox*>();QVERIFY(b);b->button(QDialogButtonBox::Save)->click();};
        w.edit(false,false);auto *dialog=w.findChildren<QDialog*>().last();dialog->findChild<QLineEdit*>()->setText("Qt project");save();
        QTRY_COMPARE_WITH_TIMEOUT(w.projects.size(),1,5000);QTRY_VERIFY(!w.loading);
        w.edit(true,false);dialog=w.findChildren<QDialog*>().last();dialog->findChild<QLineEdit*>()->setText("Qt task");save();
        QTRY_COMPARE_WITH_TIMEOUT(w.tasks.size(),1,5000);QTRY_VERIFY(!w.loading);
        w.tabs->setCurrentIndex(1);w.taskTable->selectRow(0);w.timer("start");
        QTRY_VERIFY_WITH_TIMEOUT(!w.loading&&!w.active.isEmpty(),5000);
        w.taskTable->selectRow(0);w.timer("pause");QTRY_VERIFY(!w.loading&&w.active.isEmpty());QVERIFY(w.tasks.first().toObject()["is_paused"].toBool());
        w.taskTable->selectRow(0);w.timer("start");QTRY_VERIFY(!w.loading&&!w.active.isEmpty());
        w.taskTable->selectRow(0);w.timer("stop");QTRY_VERIFY(!w.loading&&w.active.isEmpty());
        w.taskTable->selectRow(0);
        w.edit(true,true);
        dialog=w.findChildren<QDialog*>().last();
        QVERIFY(dialog->findChildren<QComboBox*>().isEmpty());
        auto *editButtons=dialog->findChild<QDialogButtonBox*>();
        QCOMPARE(editButtons->button(QDialogButtonBox::Save)->text(),QString("Сохранить"));
        editButtons->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(w.findChildren<QDialog*>().isEmpty());
        w.tabs->setCurrentIndex(2);QTRY_VERIFY(w.historyTable->rowCount()>0);
        w.editEntry(false);save();QTRY_VERIFY(w.findChildren<QDialog*>().isEmpty());QTRY_VERIFY(!w.loading);
        w.tabs->setCurrentIndex(3);QTRY_VERIFY(!w.report.isEmpty());QCOMPARE(w.reportTable->rowCount(),1);
        w.logout();QCOMPARE(w.stack->currentIndex(),0);QVERIFY(w.token.isEmpty());QCOMPARE(w.taskTable->rowCount(),0);
    }
};
QTEST_MAIN(UiSmokeTest)
#include "ui_test.moc"
