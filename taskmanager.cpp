#include "taskmanager.h"
#include "reminderthread.h"
#include "fileexporter.h"

TaskManager::TaskManager(QObject *parent) : QObject(parent)
{
    m_sqlRepo = new SqlRepository(this);
    m_reminderThread = new ReminderThread(this);
    m_fileExporter = new FileExporter(this);

    // 连接线程提醒信号
    connect(m_reminderThread, &ReminderThread::taskReminder, this, &TaskManager::onThreadReminder);
    // 连接数据库状态信号
    connect(m_sqlRepo, &SqlRepository::statusUpdated, this, &TaskManager::statusUpdated);
}

TaskManager::~TaskManager()
{
    // 停止线程
    if (m_reminderThread->isRunning()) {
        m_reminderThread->stop();
        m_reminderThread->wait();
    }
}

void TaskManager::init()
{
    // 加载分类列表
    m_categories = m_sqlRepo->getAllCategories();
    emit statusUpdated(m_sqlRepo->isConnected() ? "数据库连接正常" : "数据库连接失败");

    // 启动提醒线程（定时查询需提醒任务）
    m_reminderThread->start();
    emit statusUpdated("提醒线程已启动");

    // 初始加载所有未完成任务
    auto tasks = getFilteredTasks(-1, -1, false);
    emit tasksChanged(tasks);
}

QList<Category> TaskManager::getCategories()
{
    return m_categories;
}

bool TaskManager::addTask(const Task &task)
{
    bool success = m_sqlRepo->addTask(task);
    if (success) {
        emit statusUpdated("任务添加成功");
        // 刷新任务列表
        auto tasks = getFilteredTasks(-1, -1, false);
        emit tasksChanged(tasks);
    } else {
        emit statusUpdated("任务添加失败");
    }
    return success;
}

bool TaskManager::editTask(const Task &task)
{
    bool success = m_sqlRepo->editTask(task);
    if (success) {
        emit statusUpdated("任务编辑成功");
        auto tasks = getFilteredTasks(-1, -1, false);
        emit tasksChanged(tasks);
    } else {
        emit statusUpdated("任务编辑失败");
    }
    return success;
}

bool TaskManager::deleteTask(int taskId)
{
    bool success = m_sqlRepo->deleteTask(taskId);
    if (success) {
        emit statusUpdated("任务删除成功");
        auto tasks = getFilteredTasks(-1, -1, false);
        emit tasksChanged(tasks);
    } else {
        emit statusUpdated("任务删除失败");
    }
    return success;
}

bool TaskManager::markTaskCompleted(int taskId, bool isCompleted)
{
    bool success = m_sqlRepo->markTaskCompleted(taskId, isCompleted);
    if (success) {
        emit statusUpdated(isCompleted ? "任务标记为已完成" : "任务标记为未完成");
        auto tasks = getFilteredTasks(-1, -1, false);
        emit tasksChanged(tasks);
    } else {
        emit statusUpdated("任务状态更新失败");
    }
    return success;
}

QList<Task> TaskManager::getFilteredTasks(int priority, int categoryId, bool isCompleted)
{
    return m_sqlRepo->getTasksByFilter(priority, categoryId, isCompleted);
}

bool TaskManager::exportTasksToCsv(const QString &filePath, const QList<Task> &tasks)
{
    bool success = m_fileExporter->exportToCsv(filePath, tasks, m_categories);
    emit statusUpdated(success ? "报表导出成功" : "报表导出失败");
    return success;
}

void TaskManager::onThreadReminder(const QList<Task> &tasks)
{
    // 转发每个任务的提醒信号（UI接收后弹出对话框）
    foreach (const Task &task, tasks) {
        emit taskReminder(task);
    }
}
