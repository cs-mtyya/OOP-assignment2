#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "../Vole_machine.h"

#include <QMainWindow>
#include <QString>

class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QTextEdit;
class QResizeEvent;
class QWidget;

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void chooseProgram();
    void saveProgramAs();
    void loadProgram();
    void runProgram();
    void stepProgram();
    void resetMachine();
    void editRegister();
    void editMemory();
    void refreshStatus(const QString& message = QString());
    void setMachineLoaded(bool loaded);

    VoleMachine machine_;
    QLineEdit* programPath_;
    QLineEdit* startAddress_;
    QLineEdit* registerIndex_;
    QLineEdit* registerValue_;
    QLineEdit* memoryAddress_;
    QLineEdit* memoryValue_;
    QPushButton* runButton_;
    QPushButton* stepButton_;
    QPushButton* resetButton_;
    QPushButton* editRegisterButton_;
    QPushButton* editMemoryButton_;
    QLabel* stateBadge_;
    QPlainTextEdit* programEditor_;
    QTabWidget* monitorTabs_;
    QTextEdit* statusView_;
    QWidget* logoRevealOverlay_;
    bool programLoaded_;
};

#endif
