#include "MainWindow.h"
#include "../Instruction.h"

#include <QFileDialog>
#include <QFile>
#include <QFontDatabase>
#include <QEnterEvent>
#include <QEasingCurve>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QPainterPath>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QTabWidget>
#include <QTextEdit>
#include <QTemporaryFile>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWidget>
#include <QDir>
#include <QTimer>

#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

namespace {
class ConsoleCapture {
public:
    explicit ConsoleCapture(bool captureOutput = true, bool captureErrors = true)
        : oldOutput_(captureOutput ? std::cout.rdbuf(buffer_.rdbuf()) : nullptr),
          oldErrors_(captureErrors ? std::cerr.rdbuf(buffer_.rdbuf()) : nullptr) {}

    ~ConsoleCapture() {
        if (oldOutput_) {
            std::cout.rdbuf(oldOutput_);
        }
        if (oldErrors_) {
            std::cerr.rdbuf(oldErrors_);
        }
    }

    std::string text() const {
        return buffer_.str();
    }

private:
    std::ostringstream buffer_;
    std::streambuf* oldOutput_;
    std::streambuf* oldErrors_;
};

bool parseHexValue(const QLineEdit* input, unsigned maximum, unsigned& value) {
    bool valid = false;
    const unsigned parsed = input->text().trimmed().toUInt(&valid, 16);
    if (!valid || parsed > maximum) {
        return false;
    }
    value = parsed;
    return true;
}

QLineEdit* makeHexInput(const QString& initialValue, int maxLength) {
    auto* input = new QLineEdit(initialValue);
    input->setMaxLength(maxLength);
    input->setFixedWidth(76);
    input->setAlignment(Qt::AlignRight);
    return input;
}

void drawChipMark(QPainter& painter, const QRectF& rect) {
    painter.save();
    painter.translate(rect.topLeft());
    painter.scale(rect.width() / 100.0, rect.height() / 100.0);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(QStringLiteral("#22e6f2")), 3.8,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    painter.drawRoundedRect(QRectF(27, 21, 46, 58), 10, 10);
    for (qreal x : {40.0, 50.0, 60.0}) {
        painter.drawLine(QPointF(x, 21), QPointF(x, 8));
        painter.drawLine(QPointF(x, 79), QPointF(x, 92));
    }
    for (qreal y : {39.0, 63.0}) {
        painter.drawLine(QPointF(27, y), QPointF(11, y));
        painter.drawEllipse(QPointF(7, y), 3.2, 3.2);
        painter.drawLine(QPointF(73, y), QPointF(89, y));
        painter.drawEllipse(QPointF(93, y), 3.2, 3.2);
    }

    QPainterPath letterV;
    letterV.moveTo(36, 34);
    letterV.lineTo(49, 68);
    letterV.lineTo(64, 34);
    letterV.lineTo(75, 34);
    letterV.lineTo(55, 75);
    letterV.lineTo(44, 75);
    letterV.lineTo(25, 34);
    letterV.closeSubpath();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#22e6f2")));
    painter.drawPath(letterV);
    painter.restore();
}

class VoleChipMark : public QWidget {
public:
    explicit VoleChipMark(QWidget* parent = nullptr)
        : QWidget(parent), markPaintEnabled_(true) {
        setObjectName(QStringLiteral("logoMark"));
        setFixedSize(48, 48);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void setMarkPaintEnabled(bool enabled) {
        markPaintEnabled_ = enabled;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (!markPaintEnabled_) {
            return;
        }
        QPainter painter(this);
        drawChipMark(painter, QRectF(rect()).adjusted(1, 1, -1, -1));
    }

private:
    bool markPaintEnabled_;
};

class LogoRevealOverlay : public QWidget {
public:
    LogoRevealOverlay(QWidget* parent, VoleChipMark* headerMark)
        : QWidget(parent), headerMark_(headerMark), progress_(0.0) {
        setAttribute(Qt::WA_NoSystemBackground);
        setGeometry(parent->rect());
        beginButton_ = new QPushButton(QStringLiteral("LET'S BEGIN  →"), this);
        beginButton_->setObjectName(QStringLiteral("primaryButton"));
        beginButton_->setFixedSize(220, 52);
        beginButton_->setCursor(Qt::PointingHandCursor);
        beginButton_->setStyleSheet(QStringLiteral(
            "QPushButton { background: #5eead4; color: #041512; border: 1px solid #8af3df;"
            " border-radius: 12px; padding: 10px 22px; font-size: 11pt; font-weight: 900;"
            " letter-spacing: 1px; }"
            "QPushButton:disabled { background: #5eead4; color: #041512; }"));
        animation_.setDuration(1900);
        animation_.setStartValue(0.0);
        animation_.setEndValue(1.0);
        animation_.setEasingCurve(QEasingCurve::InOutCubic);
        connect(&animation_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value) {
                    progress_ = value.toReal();
                    update();
                });
        connect(&animation_, &QVariantAnimation::finished, this, [this] {
            headerMark_->setMarkPaintEnabled(true);
            hide();
        });
        connect(beginButton_, &QPushButton::clicked, this, [this] { begin(); });
        positionBeginButton();
    }

    void showWelcome() {
        setGeometry(parentWidget()->rect());
        progress_ = 0.0;
        headerMark_->setMarkPaintEnabled(false);
        beginButton_->show();
        positionBeginButton();
        show();
        raise();
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        positionBeginButton();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(rect(), Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

        painter.fillRect(rect(), QColor(QStringLiteral("#070b13")));

        const qreal side = 48.0 + (qMin(width() * 0.38, height() * 0.40) - 48.0)
                                      * (1.0 - progress_);
        const QPointF startCenter(width() * 0.5, height() * 0.34);
        const QPoint headerTopLeft = headerMark_->mapTo(parentWidget(), QPoint(0, 0));
        const QPointF endCenter(headerTopLeft.x() + headerMark_->width() * 0.5,
                    headerTopLeft.y() + headerMark_->height() * 0.5);
        const QPointF center = startCenter + (endCenter - startCenter) * progress_;
        const QRectF markRect(center.x() - side * 0.5, center.y() - side * 0.5,
                              side, side);
        drawChipMark(painter, markRect);

        const qreal wordmarkOpacity = qBound(0.0, 1.0 - progress_ * 1.65, 1.0);
        if (wordmarkOpacity > 0.01) {
            painter.save();
            painter.setOpacity(wordmarkOpacity);
            QFont wordmarkFont(QStringLiteral("Segoe UI"));
            wordmarkFont.setPixelSize(qMax(18, qRound(side * 0.115)));
            wordmarkFont.setWeight(QFont::Black);
            painter.setFont(wordmarkFont);
            painter.setPen(QColor(QStringLiteral("#e8edf5")));
            const qreal wordmarkY = center.y() + side * 0.70;
            painter.drawText(QRectF(0, wordmarkY, width(), side * 0.22),
                             Qt::AlignHCenter | Qt::AlignTop,
                             QStringLiteral("V O L E   M A C H I N E"));
            painter.restore();
        }

        const qreal welcomeTextOpacity = qBound(0.0, 1.0 - progress_ * 1.8, 1.0);
        if (welcomeTextOpacity > 0.01) {
            painter.save();
            painter.setOpacity(welcomeTextOpacity);
            QFont taglineFont(QStringLiteral("Segoe UI"));
            taglineFont.setPixelSize(13);
            taglineFont.setLetterSpacing(QFont::AbsoluteSpacing, 2.0);
            painter.setFont(taglineFont);
            painter.setPen(QColor(QStringLiteral("#91a4bb")));
            painter.drawText(QRectF(0, center.y() + side * 0.96, width(), 32),
                             Qt::AlignHCenter | Qt::AlignTop,
                             QStringLiteral("A TINY MACHINE. A WORLD OF INSTRUCTIONS."));
            painter.restore();
        }
    }

private:
    void begin() {
        if (animation_.state() == QAbstractAnimation::Running) {
            return;
        }
        beginButton_->hide();
        animation_.start();
    }

    void positionBeginButton() {
        if (!beginButton_) {
            return;
        }
        beginButton_->move((width() - beginButton_->width()) / 2,
                           qRound(height() * 0.84));
    }

    QVariantAnimation animation_;
    VoleChipMark* headerMark_;
    qreal progress_;
    QPushButton* beginButton_ = nullptr;
};

class AnimatedButton : public QPushButton {
public:
    explicit AnimatedButton(const QString& text, QWidget* parent = nullptr)
        : QPushButton(text, parent), overlayProgress_(0.0) {
        overlayAnimation_.setEasingCurve(QEasingCurve::OutCubic);
        connect(&overlayAnimation_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value) {
                    overlayProgress_ = value.toDouble();
                    update();
                });
    }

protected:
    void enterEvent(QEnterEvent* event) override {
        QPushButton::enterEvent(event);
        if (isEnabled()) {
            animateOverlay(0.45, 150);
        }
    }

    void leaveEvent(QEvent* event) override {
        QPushButton::leaveEvent(event);
        animateOverlay(0.0, 130);
    }

    void mousePressEvent(QMouseEvent* event) override {
        QPushButton::mousePressEvent(event);
        if (event->button() == Qt::LeftButton && isEnabled()) {
            animateOverlay(1.0, 75);
        }
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        QPushButton::mouseReleaseEvent(event);
        animateOverlay(underMouse() ? 0.45 : 0.0, 140);
    }

    void paintEvent(QPaintEvent* event) override {
        QPushButton::paintEvent(event);
        if (overlayProgress_ <= 0.001) {
            return;
        }

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        painter.setOpacity(overlayProgress_ * 0.22);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 7, 7);
    }

private:
    void animateOverlay(qreal target, int duration) {
        overlayAnimation_.stop();
        overlayAnimation_.setDuration(duration);
        overlayAnimation_.setStartValue(overlayProgress_);
        overlayAnimation_.setEndValue(target);
        overlayAnimation_.start();
    }

    QVariantAnimation overlayAnimation_;
    qreal overlayProgress_;
};
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      programPath_(nullptr),
      startAddress_(nullptr),
      registerIndex_(nullptr),
      registerValue_(nullptr),
      memoryAddress_(nullptr),
      memoryValue_(nullptr),
      runButton_(nullptr),
      stepButton_(nullptr),
      resetButton_(nullptr),
      editRegisterButton_(nullptr),
      editMemoryButton_(nullptr),
      stateBadge_(nullptr),
    programEditor_(nullptr),
    monitorTabs_(nullptr),
      statusView_(nullptr),
            logoRevealOverlay_(nullptr),
      programLoaded_(false) {
    setWindowTitle(QStringLiteral("Vole Machine Simulator"));
    setMinimumSize(1040, 700);
    resize(1280, 820);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(24, 20, 24, 22);
    root->setSpacing(18);

    auto* topBar = new QHBoxLayout;
    auto* logo = new VoleChipMark(central);
    auto* brandLayout = new QVBoxLayout;
    brandLayout->setSpacing(1);
    auto* heading = new QLabel(QStringLiteral("VOLE MACHINE"), central);
    heading->setObjectName(QStringLiteral("heading"));
    auto* subtitle = new QLabel(
        QStringLiteral("16-REGISTER MICROPROCESSOR  /  SIMULATOR CONSOLE"), central);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    brandLayout->addWidget(heading);
    brandLayout->addWidget(subtitle);
    stateBadge_ = new QLabel(QStringLiteral("●  STANDBY"), central);
    stateBadge_->setObjectName(QStringLiteral("stateBadge"));
    stateBadge_->setAlignment(Qt::AlignCenter);
    topBar->addWidget(logo);
    topBar->addLayout(brandLayout);
    topBar->addStretch();
    topBar->addWidget(stateBadge_);
    root->addLayout(topBar);

    auto* workspace = new QHBoxLayout;
    workspace->setSpacing(18);
    auto* controlColumn = new QVBoxLayout;
    controlColumn->setSpacing(14);

    auto* programGroup = new QGroupBox(QStringLiteral("01   /   LOAD PROGRAM"), central);
    programGroup->setObjectName(QStringLiteral("panel"));
    auto* programLayout = new QVBoxLayout(programGroup);
    programLayout->setSpacing(10);
    programPath_ = new QLineEdit(programGroup);
    programPath_->setPlaceholderText(QStringLiteral("Optional: open an existing .txt file"));
    auto* browseButton = new AnimatedButton(QStringLiteral("Browse files  ↗"), programGroup);
    auto* fileRow = new QHBoxLayout;
    fileRow->addWidget(programPath_, 1);
    fileRow->addWidget(browseButton);
    auto* addressLabel = new QLabel(QStringLiteral("START ADDRESS  /  HEX"), programGroup);
    addressLabel->setObjectName(QStringLiteral("fieldLabel"));
    startAddress_ = makeHexInput(QStringLiteral("00"), 2);
    startAddress_->setToolTip(QStringLiteral("Hexadecimal start address, 00–FE"));
    auto* loadButton = new AnimatedButton(QStringLiteral("↓   LOAD EDITOR INTO MEMORY"), programGroup);
    loadButton->setObjectName(QStringLiteral("primaryButton"));
    loadButton->setMinimumHeight(42);
    programLayout->addLayout(fileRow);
    programLayout->addWidget(addressLabel);
    programLayout->addWidget(startAddress_, 0, Qt::AlignLeft);
    programLayout->addWidget(loadButton);
    auto* formatHint = new QLabel(
        QStringLiteral("Write or paste 4-digit hex instructions in the Code Editor tab."), programGroup);
    formatHint->setObjectName(QStringLiteral("editHint"));
    programLayout->addWidget(formatHint);
    controlColumn->addWidget(programGroup);

    auto* executionGroup = new QGroupBox(QStringLiteral("02   /   EXECUTION"), central);
    executionGroup->setObjectName(QStringLiteral("panel"));
    auto* executionLayout = new QVBoxLayout(executionGroup);
    executionLayout->setSpacing(9);
    runButton_ = new AnimatedButton(QStringLiteral("▶   RUN EDITOR CODE"), executionGroup);
    runButton_->setObjectName(QStringLiteral("runButton"));
    stepButton_ = new AnimatedButton(QStringLiteral("▸   STEP ONE INSTRUCTION"), executionGroup);
    resetButton_ = new AnimatedButton(QStringLiteral("↺   RESET MACHINE"), executionGroup);
    runButton_->setMinimumHeight(44);
    stepButton_->setMinimumHeight(40);
    resetButton_->setMinimumHeight(40);
    executionLayout->addWidget(runButton_);
    executionLayout->addWidget(stepButton_);
    executionLayout->addWidget(resetButton_);
    controlColumn->addWidget(executionGroup);

    auto* editGroup = new QGroupBox(QStringLiteral("03   /   EDIT REGISTER / MEMORY"), central);
    editGroup->setObjectName(QStringLiteral("panel"));
    auto* editLayout = new QVBoxLayout(editGroup);
    editLayout->setSpacing(11);
    auto* editHint = new QLabel(QStringLiteral("Enter hexadecimal values, then press Apply."), editGroup);
    editHint->setObjectName(QStringLiteral("editHint"));
    editLayout->addWidget(editHint);

    auto* registerForm = new QGridLayout;
    registerForm->setHorizontalSpacing(8);
    registerForm->setVerticalSpacing(5);
    registerIndex_ = makeHexInput(QString(), 1);
    registerIndex_->setPlaceholderText(QStringLiteral("0–F"));
    registerIndex_->setToolTip(QStringLiteral("Register number in hexadecimal, from 0 to F"));
    registerValue_ = makeHexInput(QString(), 2);
    registerValue_->setPlaceholderText(QStringLiteral("00–FF"));
    registerValue_->setToolTip(QStringLiteral("New register value in hexadecimal"));
    editRegisterButton_ = new AnimatedButton(QStringLiteral("APPLY"), editGroup);
    registerForm->addWidget(new QLabel(QStringLiteral("Register index (hex)"), editGroup), 0, 0);
    registerForm->addWidget(new QLabel(QStringLiteral("New value (hex)"), editGroup), 0, 1);
    registerForm->addWidget(registerIndex_, 1, 0);
    registerForm->addWidget(registerValue_, 1, 1);
    registerForm->addWidget(editRegisterButton_, 1, 2);

    auto* memoryForm = new QGridLayout;
    memoryForm->setHorizontalSpacing(8);
    memoryForm->setVerticalSpacing(5);
    memoryAddress_ = makeHexInput(QString(), 2);
    memoryAddress_->setPlaceholderText(QStringLiteral("00–FF"));
    memoryAddress_->setToolTip(QStringLiteral("Memory address in hexadecimal, from 00 to FF"));
    memoryValue_ = makeHexInput(QString(), 2);
    memoryValue_->setPlaceholderText(QStringLiteral("00–FF"));
    memoryValue_->setToolTip(QStringLiteral("Byte to write at that address, in hexadecimal"));
    editMemoryButton_ = new AnimatedButton(QStringLiteral("APPLY"), editGroup);
    memoryForm->addWidget(new QLabel(QStringLiteral("Memory address (hex)"), editGroup), 0, 0);
    memoryForm->addWidget(new QLabel(QStringLiteral("New value (hex)"), editGroup), 0, 1);
    memoryForm->addWidget(memoryAddress_, 1, 0);
    memoryForm->addWidget(memoryValue_, 1, 1);
    memoryForm->addWidget(editMemoryButton_, 1, 2);
    editLayout->addLayout(registerForm);
    editLayout->addLayout(memoryForm);
    controlColumn->addWidget(editGroup);
    controlColumn->addStretch();
    workspace->addLayout(controlColumn, 4);

    monitorTabs_ = new QTabWidget(central);
    monitorTabs_->setObjectName(QStringLiteral("monitorTabs"));
    auto* editorPage = new QWidget(monitorTabs_);
    auto* editorLayout = new QVBoxLayout(editorPage);
    editorLayout->setContentsMargins(12, 12, 12, 12);
    auto* editorToolbar = new QHBoxLayout;
    auto* editorHint = new QLabel(
        QStringLiteral("One 4-digit hexadecimal instruction per line. Lines starting with ; are comments."),
        editorPage);
    editorHint->setObjectName(QStringLiteral("monitorHint"));
    auto* saveButton = new AnimatedButton(QStringLiteral("Save As…"), editorPage);
    editorToolbar->addWidget(editorHint, 1);
    editorToolbar->addWidget(saveButton);
    programEditor_ = new QPlainTextEdit(editorPage);
    programEditor_->setObjectName(QStringLiteral("codeEditor"));
    programEditor_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    programEditor_->setPlaceholderText(
        QStringLiteral("; Enter your program here\n200A\n210F\nC000"));
    editorLayout->addLayout(editorToolbar);
    editorLayout->addWidget(programEditor_, 1);
    monitorTabs_->addTab(editorPage, QStringLiteral("Code Editor"));

    auto* monitorGroup = new QWidget(monitorTabs_);
    auto* monitorLayout = new QVBoxLayout(monitorGroup);
    monitorLayout->setContentsMargins(12, 12, 12, 12);
    auto* monitorHint = new QLabel(
        QStringLiteral("CPU  /  REGISTERS  /  256-BYTE MEMORY  /  SCREEN"), monitorGroup);
    monitorHint->setObjectName(QStringLiteral("monitorHint"));
    statusView_ = new QTextEdit(monitorGroup);
    statusView_->setObjectName(QStringLiteral("terminal"));
    statusView_->setReadOnly(true);
    statusView_->setLineWrapMode(QTextEdit::NoWrap);
    statusView_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    statusView_->setMinimumWidth(530);
    monitorLayout->addWidget(monitorHint);
    monitorLayout->addWidget(statusView_, 1);
    monitorTabs_->addTab(monitorGroup, QStringLiteral("Machine Monitor"));
    workspace->addWidget(monitorTabs_, 7);
    root->addLayout(workspace, 1);

    setCentralWidget(central);
    setStyleSheet(QStringLiteral(
        "QMainWindow, QWidget { background: #090d18; color: #e6edf7; font-family: 'Segoe UI'; font-size: 10pt; }"
        "QWidget#logoMark { background: transparent; }"
        "QLabel#heading { color: #f2f7ff; font-size: 21px; font-weight: 800; letter-spacing: 3px; }"
        "QLabel#subtitle, QLabel#monitorHint { color: #76869f; font-size: 9px; letter-spacing: 1px; }"
        "QLabel#stateBadge { color: #67e8c1; background: #10251f; border: 1px solid #1e5143;"
        " border-radius: 12px; padding: 8px 14px; font-size: 9px; font-weight: 800; letter-spacing: 1px; }"
        "QGroupBox#panel, QGroupBox#monitorPanel { background: #0e1422; border: 1px solid #202b3e;"
        " border-radius: 12px; margin-top: 13px; padding: 14px; font-size: 9px;"
        " font-weight: 800; letter-spacing: 1px; color: #93a4bd; }"
        "QGroupBox#monitorPanel { background: #0b111d; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 14px; padding: 0 7px; }"
        "QLineEdit { background: #090f1b; border: 1px solid #27344a; border-radius: 7px;"
        " padding: 9px 10px; color: #d5e5f7; selection-background-color: #14b8a6; }"
        "QLineEdit:focus { border: 1px solid #2dd4bf; }"
        "QLabel#fieldLabel { color: #8292aa; font-size: 8px; font-weight: 800; letter-spacing: 1px; }"
        "QLabel#editHint { color: #8292aa; font-size: 9px; font-weight: 400; letter-spacing: 0px; }"
        "QTextEdit#terminal { background: #070b13; color: #9debd9; border: 1px solid #1d2b37;"
        " border-radius: 8px; padding: 14px; selection-background-color: #0e7490; font-size: 10pt; }"
        "QPlainTextEdit#codeEditor { background: #070b13; color: #9debd9; border: 1px solid #1d2b37;"
        " border-radius: 8px; padding: 12px; selection-background-color: #0e7490; font-size: 10pt; }"
        "QTabWidget#monitorTabs::pane { border: 1px solid #202b3e; border-radius: 8px; top: -1px; }"
        "QTabBar::tab { background: #111a2a; color: #8292aa; padding: 9px 16px;"
        " border: 1px solid #202b3e; border-bottom: none; border-top-left-radius: 6px;"
        " border-top-right-radius: 6px; margin-right: 4px; }"
        "QTabBar::tab:selected { background: #0e1422; color: #5eead4; }"
        "QPushButton { background: #182235; border: 1px solid #2b3a51; border-radius: 7px;"
        " padding: 9px 12px; color: #c9d6e8; font-weight: 700; }"
        "QPushButton:disabled { color: #536176; background: #111827; border-color: #202a39; }"
        "QPushButton#primaryButton { color: #041512; background: #5eead4; border: none; font-weight: 900; }"
        "QPushButton#runButton { color: #06120e; background: #34d399; border: none; font-weight: 900; }"));

    connect(browseButton, &QPushButton::clicked, this, [this] { chooseProgram(); });
    connect(saveButton, &QPushButton::clicked, this, [this] { saveProgramAs(); });
    connect(loadButton, &QPushButton::clicked, this, [this] { loadProgram(); });
    connect(runButton_, &QPushButton::clicked, this, [this] { runProgram(); });
    connect(stepButton_, &QPushButton::clicked, this, [this] { stepProgram(); });
    connect(resetButton_, &QPushButton::clicked, this, [this] { resetMachine(); });
    connect(editRegisterButton_, &QPushButton::clicked, this, [this] { editRegister(); });
    connect(editMemoryButton_, &QPushButton::clicked, this, [this] { editMemory(); });
    connect(programEditor_, &QPlainTextEdit::textChanged, this, [this] {
        machine_.reset();
        setMachineLoaded(false);
        refreshStatus(QStringLiteral("Editor changed. Run to load and execute the current code."));
    });

    setMachineLoaded(false);
    refreshStatus(QStringLiteral("Ready. Load a program to begin."));
    auto* logoReveal = new LogoRevealOverlay(this, logo);
    logoRevealOverlay_ = logoReveal;
    QTimer::singleShot(0, logoReveal, [logoReveal] { logoReveal->showWelcome(); });
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (logoRevealOverlay_ && logoRevealOverlay_->isVisible()) {
        logoRevealOverlay_->setGeometry(rect());
        logoRevealOverlay_->raise();
    }
}

void MainWindow::chooseProgram() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open Vole program"), QString(),
        QStringLiteral("Text files (*.txt);;All files (*)"));
    if (!path.isEmpty()) {
        QFile sourceFile(path);
        if (!sourceFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, QStringLiteral("Could not open file"),
                                 QStringLiteral("The selected program file could not be read."));
            return;
        }
        programEditor_->setPlainText(QString::fromUtf8(sourceFile.readAll()));
        programPath_->setText(path);
    }
}

void MainWindow::saveProgramAs() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save Vole program"), QStringLiteral("program.txt"),
        QStringLiteral("Text files (*.txt);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }

    QFile destination(path);
    if (!destination.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Could not save file"),
                             QStringLiteral("The selected file could not be written."));
        return;
    }
    destination.write(programEditor_->toPlainText().toUtf8());
    programPath_->setText(path);
}

void MainWindow::loadProgram() {
    setMachineLoaded(false);
    unsigned address = 0;
    if (!parseHexValue(startAddress_, 0xFF, address)) {
        QMessageBox::warning(this, QStringLiteral("Invalid start address"),
                             QStringLiteral("Enter a hexadecimal address from 00 to FF."));
        return;
    }
    const QByteArray source = programEditor_->toPlainText().toUtf8();
    if (source.trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Program is empty"),
                             QStringLiteral("Enter or open a hexadecimal program before loading."));
        return;
    }

    bool loaded = false;
    std::string diagnostics;
    {
        QTemporaryFile temporary(QDir::current().filePath(QStringLiteral(".vole_gui_XXXXXX")));
        if (!temporary.open()) {
            QMessageBox::critical(this, QStringLiteral("Could not prepare program"),
                                  QStringLiteral("A temporary file could not be created for loading."));
            return;
        }
        if (temporary.write(source) != source.size() || !temporary.flush()) {
            QMessageBox::critical(this, QStringLiteral("Could not prepare program"),
                                  QStringLiteral("The program text could not be written for loading."));
            return;
        }
        const QByteArray localPath = QDir::toNativeSeparators(temporary.fileName()).toLocal8Bit();
        temporary.close();

        ConsoleCapture capture(false, true);
        loaded = machine_.loadProgram(localPath.toStdString(), static_cast<std::uint8_t>(address));
        diagnostics = capture.text();
    }

    setMachineLoaded(loaded);
    if (loaded) {
        refreshStatus(QStringLiteral("Loaded editor program at 0x%1")
                          .arg(QString::number(address, 16)
                                   .rightJustified(2, QLatin1Char('0')).toUpper()));
        monitorTabs_->setCurrentIndex(1);
    } else {
        QString message = QStringLiteral("Program could not be loaded.");
        if (!diagnostics.empty()) {
            message += QLatin1Char('\n') + QString::fromLocal8Bit(diagnostics.data(),
                                                                  static_cast<int>(diagnostics.size()));
        }
        refreshStatus(message);
        QMessageBox::warning(this, QStringLiteral("Load failed"), message);
    }
}

void MainWindow::runProgram() {
    // Always load the current editor contents so Run works directly from the editor
    // and never executes an older version of the program.
    loadProgram();
    if (!programLoaded_) {
        return;
    }
    std::string output;
    {
        ConsoleCapture capture;
        machine_.run();
        output = capture.text();
    }
    QString message = QStringLiteral("Execution finished.");
    if (!output.empty()) {
        message += QLatin1Char('\n') + QString::fromLocal8Bit(output.data(),
                                                               static_cast<int>(output.size())).trimmed();
    }
    refreshStatus(message);
}

void MainWindow::stepProgram() {
    if (!programLoaded_) {
        return;
    }

    std::string status;
    {
        ConsoleCapture capture;
        machine_.step();
        machine_.showStatus();
        status = capture.text();
    }

    QString message = QStringLiteral("Executed one instruction.");
    const QString statusText = QString::fromLocal8Bit(status.data(),
                                                       static_cast<int>(status.size()));
    const QRegularExpression pcPattern(QStringLiteral("PC: 0x([0-9A-Fa-f]+)"));
    const QRegularExpression irPattern(QStringLiteral("IR: 0x([0-9A-Fa-f]+)"));
    const auto pcMatch = pcPattern.match(statusText);
    const auto irMatch = irPattern.match(statusText);
    const bool halted = statusText.contains(QStringLiteral("Halted: true"),
                                            Qt::CaseInsensitive);

    if (halted && pcMatch.hasMatch() && irMatch.hasMatch()) {
        bool pcValid = false;
        bool irValid = false;
        const unsigned pc = pcMatch.captured(1).toUInt(&pcValid, 16);
        const unsigned rawInstruction = irMatch.captured(1).toUInt(&irValid, 16);
        if (pcValid && irValid &&
            !Instruction(static_cast<std::uint16_t>(rawInstruction)).isValid()) {
            const unsigned instructionAddress = (pc - 2u) & 0xFFu;
            message = QStringLiteral("CPU Error: Invalid instruction 0x%1 at address 0x%2.")
                          .arg(QString::number(rawInstruction, 16)
                                   .rightJustified(4, QLatin1Char('0')).toUpper(),
                               QString::number(instructionAddress, 16)
                                   .rightJustified(2, QLatin1Char('0')).toUpper());
        }
    }

    refreshStatus(message);
}

void MainWindow::resetMachine() {
    machine_.reset();
    setMachineLoaded(false);
    refreshStatus(QStringLiteral("Machine reset. Load a program to execute again."));
}

void MainWindow::editRegister() {
    unsigned index = 0;
    unsigned value = 0;
    if (!parseHexValue(registerIndex_, 0x0F, index) ||
        !parseHexValue(registerValue_, 0xFF, value)) {
        QMessageBox::warning(this, QStringLiteral("Invalid register value"),
                             QStringLiteral("Register index must be 0–F and value must be 00–FF (hex)."));
        return;
    }
    machine_.editRegister(static_cast<std::uint8_t>(index),
                          static_cast<std::uint8_t>(value));
    refreshStatus(QStringLiteral("Set R%1 to 0x%2.")
                      .arg(QString::number(index, 16).toUpper(),
                           QString::number(value, 16)
                               .rightJustified(2, QLatin1Char('0')).toUpper()));
}

void MainWindow::editMemory() {
    unsigned address = 0;
    unsigned value = 0;
    if (!parseHexValue(memoryAddress_, 0xFF, address) ||
        !parseHexValue(memoryValue_, 0xFF, value)) {
        QMessageBox::warning(this, QStringLiteral("Invalid memory value"),
                             QStringLiteral("Memory address and value must be hexadecimal bytes (00–FF)."));
        return;
    }
    machine_.editMemory(static_cast<std::uint8_t>(address),
                        static_cast<std::uint8_t>(value));
    refreshStatus(QStringLiteral("Set memory 0x%1 to 0x%2.")
                      .arg(QString::number(address, 16)
                               .rightJustified(2, QLatin1Char('0')).toUpper(),
                           QString::number(value, 16)
                               .rightJustified(2, QLatin1Char('0')).toUpper()));
}

void MainWindow::refreshStatus(const QString& message) {
    std::string status;
    {
        ConsoleCapture capture;
        machine_.showStatus();
        status = capture.text();
    }

    QString viewText;
    if (!message.isEmpty()) {
        viewText = message + QStringLiteral("\n\n");
    }
    viewText += QString::fromLocal8Bit(status.data(), static_cast<int>(status.size()));
    statusView_->setPlainText(viewText);

    const bool halted = viewText.contains(QStringLiteral("Halted: true"), Qt::CaseInsensitive);
    if (halted) {
        stateBadge_->setText(QStringLiteral("■  HALTED"));
        stateBadge_->setStyleSheet(QStringLiteral(
            "color: #fca5a5; background: #2a171c; border: 1px solid #63313a;"
            " border-radius: 12px; padding: 8px 14px; font-size: 9px; font-weight: 800; letter-spacing: 1px;"));
    } else if (programLoaded_) {
        stateBadge_->setText(QStringLiteral("●  PROGRAM LOADED"));
        stateBadge_->setStyleSheet(QStringLiteral(
            "color: #67e8c1; background: #10251f; border: 1px solid #1e5143;"
            " border-radius: 12px; padding: 8px 14px; font-size: 9px; font-weight: 800; letter-spacing: 1px;"));
    } else {
        stateBadge_->setText(QStringLiteral("●  STANDBY"));
        stateBadge_->setStyleSheet(QStringLiteral(
            "color: #a5b4fc; background: #191a32; border: 1px solid #35365f;"
            " border-radius: 12px; padding: 8px 14px; font-size: 9px; font-weight: 800; letter-spacing: 1px;"));
    }
    runButton_->setEnabled(true);
    stepButton_->setEnabled(programLoaded_ && !halted);
}

void MainWindow::setMachineLoaded(bool loaded) {
    programLoaded_ = loaded;
    runButton_->setEnabled(true);
    stepButton_->setEnabled(loaded);
    resetButton_->setEnabled(loaded);
    editRegisterButton_->setEnabled(loaded);
    editMemoryButton_->setEnabled(loaded);
}
