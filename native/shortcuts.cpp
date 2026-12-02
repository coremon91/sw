#include "window.hpp"
#include <QApplication>
#include <QAbstractSpinBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>
#include <QKeyEvent>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <iostream>

namespace sw {
namespace {
constexpr const char* ids[]={"input1","input2","input3","input4","cut","cgOn","cgOff","dve","autoMix"};
constexpr const char* names[]={"INPUT 1 → PVW","INPUT 2 → PVW","INPUT 3 → PVW","INPUT 4 → PVW","CUT · 즉시 영상 전환","CG ON · PVW 설정을 PGM에 적용","CG OFF · PGM CG 내리기","DVE · PVW PIP 켜기 / 끄기","AUTO MIX"};
constexpr const char* defaults[]={"Q","W","E","R","A","S","D","F","Return"};
constexpr const char* settingsKey="shortcuts/v1";
}

Window::ShortcutKeys Window::shortcutKeys() const {
    ShortcutKeys keys;for(int i=0;i<shortcutCount;++i)keys[i]=shortcuts_[i]->key();return keys;
}
bool Window::validateShortcuts(const ShortcutKeys& keys,QString& error) const {
    for(int i=0;i<shortcutCount;++i) {
        if(keys[i].isEmpty())continue;
        const auto key=keys[i][0].key();
        if(keys[i].count()!=1||key==Qt::Key_unknown||key==Qt::Key_Shift||key==Qt::Key_Control
            ||key==Qt::Key_Alt||key==Qt::Key_Meta||key==Qt::Key_Tab||key==Qt::Key_Backtab||key==Qt::Key_Escape) {
            error=QString("%1: Tab / Esc / 보조키 단독 지정은 사용할 수 없습니다. 한 번에 누르는 키 조합을 지정하세요.").arg(names[i]);return false;
        }
        for(int j=0;j<i;++j)if(keys[i]==keys[j]) {
            error=QString("중복 키 %1: %2 / %3. 현재 적용된 키는 유지됩니다.")
                .arg(keys[i].toString(QKeySequence::NativeText),names[j],names[i]);return false;
        }
    }
    return true;
}
QByteArray Window::encodeShortcuts(const ShortcutKeys& keys) const {
    QJsonObject bindings;for(int i=0;i<shortcutCount;++i)bindings.insert(ids[i],keys[i].toString(QKeySequence::PortableText));
    return QJsonDocument(QJsonObject{{"schema",1},{"bindings",bindings}}).toJson(QJsonDocument::Compact);
}
bool Window::decodeShortcuts(const QByteArray& bytes,ShortcutKeys& keys,QString& error) const {
    const auto doc=QJsonDocument::fromJson(bytes);const auto root=doc.object();
    if(!doc.isObject()||root.value("schema")!=QJsonValue(1)||!root.value("bindings").isObject()) {
        error="저장된 단축키 형식이 올바르지 않습니다.";return false;
    }
    ShortcutKeys decoded;const auto bindings=root.value("bindings").toObject();
    for(int i=0;i<shortcutCount;++i) {
        const auto text=bindings.value(ids[i]);
        if(!text.isString()){error="저장된 단축키 항목이 누락되었습니다.";return false;}
        decoded[i]=QKeySequence::fromString(text.toString(),QKeySequence::PortableText);
        if(!text.toString().isEmpty()&&decoded[i].isEmpty()){error="저장된 키를 해석할 수 없습니다.";return false;}
    }
    if(!validateShortcuts(decoded,error))return false;
    keys=decoded;return true;
}
void Window::applyShortcuts(const ShortcutKeys& keys) {
    for(int i=0;i<shortcutCount;++i){shortcuts_[i]->setKey(keys[i]);shortcutEditors_[i]->setKeySequence(keys[i]);}
    auto suffix=[&](int i){return keys[i].isEmpty()?QString():"  ["+keys[i].toString(QKeySequence::NativeText)+"]";};
    for(int i=0;i<4;++i)previewButtons_[i]->setText(QString("INPUT %1").arg(i+1)+suffix(i));
    cut_->setText("CUT\n"+suffix(4));cgOn_->setText("CG ON"+suffix(5)+"\nPVW 설정 적용");cgOff_->setText("CG OFF"+suffix(6));
    dveEnabled_->setText("PVW PIP 사용"+suffix(7));auto_->setText("AUTO MIX\n"+suffix(8));
    QStringList hints;for(int i=0;i<shortcutCount;++i)if(!keys[i].isEmpty())hints<<keys[i].toString(QKeySequence::NativeText)+" "+QString::fromUtf8(names[i]);
    shortcutHint_->setText(hints.join(" · "));shortcutHint_->setToolTip(shortcutHint_->text());
    refreshShortcutAvailability();
}
void Window::refreshShortcutAvailability() {
    bool editing=false;
    for(auto* p=QApplication::focusWidget();p;p=p->parentWidget()) {
        if(qobject_cast<QLineEdit*>(p)||qobject_cast<QAbstractSpinBox*>(p)||qobject_cast<QComboBox*>(p)
            ||qobject_cast<QKeySequenceEdit*>(p)||qobject_cast<QTextEdit*>(p)||qobject_cast<QPlainTextEdit*>(p)) {editing=true;break;}
    }
    const bool enabled=tabs_->currentIndex()==0&&!editing&&QApplication::activeModalWidget()==nullptr;
    for(auto* shortcut:shortcuts_)if(shortcut)shortcut->setEnabled(enabled);
}
void Window::setupShortcuts(QTabWidget* sections) {
    auto* page=new QWidget;auto* layout=new QVBoxLayout(page);sections->insertTab(1,page,"단축키");
    auto* help=new QLabel("키 입력칸을 클릭한 뒤 원하는 키를 누르세요. Ctrl 등의 조합도 가능합니다. ×로 지우면 해당 기능의 단축키를 해제합니다.\n스위처 탭에서 SW가 활성 창일 때만 동작합니다. 설정·플레이어 탭과 입력칸 편집 중에는 동작하지 않습니다.\nDVE는 PVW만 변경하며, PGM 적용에는 CUT / AUTO를 사용합니다.");
    help->setWordWrap(true);layout->addWidget(help);auto* form=new QFormLayout;layout->addLayout(form);
    for(int i=0;i<shortcutCount;++i) {
        shortcuts_[i]=new QShortcut(this);shortcuts_[i]->setContext(Qt::WindowShortcut);shortcuts_[i]->setAutoRepeat(false);
        auto* edit=new QKeySequenceEdit;shortcutEditors_[i]=edit;edit->setMaximumSequenceLength(1);edit->setClearButtonEnabled(true);
        edit->setObjectName(QString("shortcut_%1").arg(ids[i]));form->addRow(QString::fromUtf8(names[i]),edit);
        connect(edit,&QKeySequenceEdit::keySequenceChanged,this,[this]{if(shortcutStatus_)shortcutStatus_->setText("변경한 키는 아직 적용되지 않았습니다. 적용 및 저장을 누르세요.");});
        connect(shortcuts_[i],&QShortcut::activated,this,[this,i]{
            if(i<4)previewButtons_[i]->click();
            else if(i==4)cut_->click();else if(i==5)cgOn_->click();else if(i==6)cgOff_->click();
            else if(i==7)dveEnabled_->click();else auto_->click();
        });
    }
    auto* row=new QHBoxLayout;auto* save=new QPushButton("적용 및 저장");auto* reset=new QPushButton("기본키 불러오기");auto* cancel=new QPushButton("변경 취소");
    row->addWidget(save);row->addWidget(reset);row->addWidget(cancel);row->addStretch();layout->addLayout(row);
    shortcutStatus_=new QLabel;shortcutStatus_->setWordWrap(true);layout->addWidget(shortcutStatus_);layout->addStretch();
    connect(save,&QPushButton::clicked,this,[this]{
        ShortcutKeys keys;for(int i=0;i<shortcutCount;++i)keys[i]=shortcutEditors_[i]->keySequence();QString error;
        if(!validateShortcuts(keys,error)){shortcutStatus_->setText(error);return;}
        QSettings settings;settings.setValue(settingsKey,encodeShortcuts(keys));settings.sync();
        if(settings.status()!=QSettings::NoError){shortcutStatus_->setText("저장에 실패했습니다. 현재 적용된 키는 유지됩니다.");return;}
        applyShortcuts(keys);shortcutStatus_->setText("단축키 적용 및 저장 완료 · 다음 실행에서도 유지됩니다. 스위처 탭에서 사용하세요.");
    });
    connect(reset,&QPushButton::clicked,this,[this]{for(int i=0;i<shortcutCount;++i)shortcutEditors_[i]->setKeySequence(QKeySequence(defaults[i]));shortcutStatus_->setText("기본키를 불러왔습니다. 적용 및 저장을 누르면 반영됩니다.");});
    connect(cancel,&QPushButton::clicked,this,[this]{applyShortcuts(shortcutKeys());shortcutStatus_->setText("미저장 변경을 취소했습니다.");});
    ShortcutKeys keys;for(int i=0;i<shortcutCount;++i)keys[i]=QKeySequence(defaults[i]);
    QSettings settings;QString error;const bool valid=!settings.contains(settingsKey)||decodeShortcuts(settings.value(settingsKey).toByteArray(),keys,error);
    applyShortcuts(keys);shortcutStatus_->setText(valid?"현재 단축키가 적용되어 있습니다. 변경 후 적용 및 저장을 누르세요.":error+" 기본키를 적용했습니다.");
    connect(qApp,&QApplication::focusChanged,this,[this]{refreshShortcutAvailability();});
    connect(tabs_,&QTabWidget::currentChanged,this,[this]{refreshShortcutAvailability();});
}

bool Window::verifyShortcuts() {
    // Exercise serialization, rejection without partial mutation and actual Qt key dispatch.
    const auto original=shortcutKeys();ShortcutKeys keys;for(int i=0;i<shortcutCount;++i)keys[i]=QKeySequence(defaults[i]);
    QString error;bool valid=validateShortcuts(keys,error);auto duplicate=keys;duplicate[1]=duplicate[0];
    valid=valid&&!validateShortcuts(duplicate,error);auto decoded=keys;
    valid=valid&&!decodeShortcuts(encodeShortcuts(duplicate),decoded,error)&&decoded==keys;
    auto custom=keys;custom[0]=QKeySequence("Ctrl+1");custom[8]=QKeySequence();
    QTemporaryDir directory;bool persisted=false;
    if(directory.isValid()) {
        {QSettings saved(directory.filePath("shortcuts.ini"),QSettings::IniFormat);saved.setValue(settingsKey,encodeShortcuts(custom));saved.sync();}
        QSettings loaded(directory.filePath("shortcuts.ini"),QSettings::IniFormat);
        persisted=decodeShortcuts(loaded.value(settingsKey).toByteArray(),decoded,error)&&decoded==custom;
    }
    applyShortcuts(keys);tabs_->setCurrentIndex(0);showNormal();activateWindow();raise();
    for(int i=0;i<4;++i)QApplication::processEvents();
    std::array<int,shortcutCount> hits{};std::vector<QMetaObject::Connection> connections;
    for(int i=0;i<shortcutCount;++i){
        QAbstractButton* button=i<4?static_cast<QAbstractButton*>(previewButtons_[i]):i==4?cut_:i==5?cgOn_:i==6?cgOff_:i==7?static_cast<QAbstractButton*>(dveEnabled_):auto_;
        button->setEnabled(true);connections.push_back(connect(button,&QAbstractButton::clicked,this,[&,i]{++hits[i];}));
    }
    dvePanel_->setEnabled(true);
    auto press=[&](int key,Qt::KeyboardModifiers modifiers=Qt::NoModifier,bool repeat=false){
        auto* target=QApplication::focusWidget();if(!target)target=this;
        QKeyEvent down(QEvent::KeyPress,key,modifiers,QString(),repeat);QApplication::sendEvent(target,&down);
        QKeyEvent up(QEvent::KeyRelease,key,modifiers);QApplication::sendEvent(target,&up);
    };
    previewButtons_[0]->setFocus();refreshShortcutAvailability();
    for(int i=0;i<shortcutCount;++i)press(keys[i][0].key());
    const bool actions=std::all_of(hits.begin(),hits.end(),[](int n){return n==1;});
    press(Qt::Key_A,Qt::NoModifier,true);const bool noRepeat=hits[4]==1;
    duration_->setFocus();refreshShortcutAvailability();press(Qt::Key_A);bool guarded=hits[4]==1;
    tabs_->setCurrentIndex(2);press(Qt::Key_A);guarded=guarded&&hits[4]==1;
    tabs_->setCurrentIndex(1);press(Qt::Key_A);guarded=guarded&&hits[4]==1;
    tabs_->setCurrentIndex(0);previewButtons_[0]->setFocus();refreshShortcutAvailability();
    cut_->setEnabled(false);press(Qt::Key_A);guarded=guarded&&hits[4]==1;
    applyShortcuts(custom);press(Qt::Key_Q);press(Qt::Key_1,Qt::ControlModifier);press(Qt::Key_Return);
    const bool rebound=hits[0]==2&&hits[8]==1;
    for(const auto& connection:connections)disconnect(connection);
    applyShortcuts(original);update();
    std::cout<<"{\"shortcut_validation\":"<<valid<<",\"shortcut_persistence\":"<<persisted<<",\"shortcut_key_dispatch\":"<<actions
        <<",\"shortcut_no_repeat\":"<<noRepeat<<",\"shortcut_focus_guards\":"<<guarded<<",\"shortcut_rebind_clear\":"<<rebound<<"}\n";
    return valid&&persisted&&actions&&noRepeat&&guarded&&rebound;
}
}
