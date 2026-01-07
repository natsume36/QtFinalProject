#include "mainwindow.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_taskManager(new TaskManager(this))
    , m_taskModel(new TaskModel(this))
    , m_addTaskDialog(new AddTaskDialog(this))
{
    initUI(); // 初始化整体UI
    loadCategoriesToComboBox(); // 加载分类到下拉框

    // 连接任务变化信号（刷新表格）
    connect(m_taskManager, &TaskManager::tasksChanged, this, [=](const QList<Task> &tasks) {
        m_taskModel->setTasks(tasks, m_taskManager->getCategories());
        statusBar()->showMessage(QString("当前显示 %1 条任务 | 数据库连接正常").arg(tasks.size()), 3000);
    });

    // 连接提醒信号（弹出对话框）
    connect(m_taskManager, &TaskManager::taskReminder, this, [=](const Task &task) {
        QMessageBox::information(this, tr("任务提醒"),
                                 tr("⚠️ 即将到期任务\n任务名称：%1\n截止时间：%2\n请及时处理！")
                                     .arg(task.title).arg(task.deadline.toString("yyyy-MM-dd HH:mm")));
    });

    // 初始化系统（加载数据、启动线程）
    m_taskManager->init();
}

MainWindow::~MainWindow()
{
}

void MainWindow::initUI()
{
    // 设置窗口基本属性
    setWindowTitle(tr("个人工作与任务管理系统"));
    setMinimumSize(800, 600); // 最小窗口尺寸

    // 创建中心部件
    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *centralLayout = new QVBoxLayout(centralWidget);
    centralLayout->setContentsMargins(10, 10, 10, 10);
    centralLayout->setSpacing(8);
    setCentralWidget(centralWidget);

    // 初始化各模块
    initToolBar();
    initFilterWidget();
    initTableView();

    // 将筛选区和任务列表加入中心布局
    centralLayout->addWidget(m_filterWidget);
    centralLayout->addWidget(m_tableView);

    // 初始化状态栏
    statusBar()->showMessage(tr("系统已就绪"), 2000);
}

void MainWindow::initToolBar()
{
    m_toolBar = addToolBar(tr("主工具栏"));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); // 图标+文字

    // 添加按钮
    QAction *actAdd = new QAction(QIcon::fromTheme("list-add"), tr("添加任务"), this);
    QAction *actEdit = new QAction(QIcon::fromTheme("document-edit"), tr("编辑任务"), this);
    QAction *actDelete = new QAction(QIcon::fromTheme("list-remove"), tr("删除任务"), this);
    QAction *actMark = new QAction(QIcon::fromTheme("task-complete"), tr("标记完成"), this);
    QAction *actExport = new QAction(QIcon::fromTheme("document-export"), tr("导出报表"), this);

    // 连接按钮信号
    connect(actAdd, &QAction::triggered, this, &MainWindow::onAddTaskClicked);
    connect(actEdit, &QAction::triggered, this, &MainWindow::onEditTaskClicked);
    connect(actDelete, &QAction::triggered, this, &MainWindow::onDeleteTaskClicked);
    connect(actMark, &QAction::triggered, this, &MainWindow::onMarkCompletedClicked);
    connect(actExport, &QAction::triggered, this, &MainWindow::onExportCsvClicked);

    // 添加到工具栏
    m_toolBar->addAction(actAdd);
    m_toolBar->addAction(actEdit);
    m_toolBar->addAction(actDelete);
    m_toolBar->addAction(actMark);
    m_toolBar->addSeparator(); // 分隔线
    m_toolBar->addAction(actExport);
}

void MainWindow::initFilterWidget()
{
    m_filterWidget = new QWidget(this);
    QHBoxLayout *filterLayout = new QHBoxLayout(m_filterWidget);
    filterLayout->setContentsMargins(0, 0, 0, 0);
    filterLayout->setSpacing(10);

    // 优先级筛选
    m_cmbPriority = new QComboBox(this);
    m_cmbPriority->addItems({tr("全部优先级"), tr("低优先级"), tr("中优先级"), tr("高优先级")});
    filterLayout->addWidget(new QLabel(tr("优先级：")));
    filterLayout->addWidget(m_cmbPriority);

    // 分类筛选
    m_cmbCategory = new QComboBox(this);
    m_cmbCategory->addItem(tr("全部分类")); // 后续加载数据库分类
    filterLayout->addWidget(new QLabel(tr("分类：")));
    filterLayout->addWidget(m_cmbCategory);

    // 完成状态筛选
    m_cmbCompleted = new QComboBox(this);
    m_cmbCompleted->addItems({tr("全部状态"), tr("未完成"), tr("已完成")});
    filterLayout->addWidget(new QLabel(tr("完成状态：")));
    filterLayout->addWidget(m_cmbCompleted);

    // 重置筛选按钮
    m_btnResetFilter = new QPushButton(tr("重置筛选"), this);
    connect(m_btnResetFilter, &QPushButton::clicked, this, &MainWindow::onResetFilterClicked);
    filterLayout->addStretch(); // 拉伸空白
    filterLayout->addWidget(m_btnResetFilter);

    // 连接筛选变化信号
    connect(m_cmbPriority, &QComboBox::currentIndexChanged, this, &MainWindow::onFilterChanged);
    connect(m_cmbCategory, &QComboBox::currentIndexChanged, this, &MainWindow::onFilterChanged);
    connect(m_cmbCompleted, &QComboBox::currentIndexChanged, this, &MainWindow::onFilterChanged);
}

void MainWindow::initTableView()
{
    m_tableView = new QTableView(this);
    m_tableView->setModel(m_taskModel);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows); // 整行选择
    m_tableView->setSelectionMode(QAbstractItemView::SingleSelection); // 单选
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);   // 禁止直接编辑
    m_tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); // 列宽自适应
    m_tableView->verticalHeader()->setVisible(false); // 隐藏行号
    m_tableView->setAlternatingRowColors(true); // 隔行变色
}

void MainWindow::loadCategoriesToComboBox()
{
    // 清空原有项（保留“全部分类”）
    m_cmbCategory->clear();
    m_cmbCategory->addItem(tr("全部分类"), -1);

    // 加载数据库中的分类
    QList<Category> categories = m_taskManager->getCategories();
    for (const Category &cat : categories) {
        m_cmbCategory->addItem(cat.categoryName, cat.categoryId);
    }
}

// ------------------------ 槽函数实现 ------------------------
void MainWindow::onAddTaskClicked()
{
    m_addTaskDialog->setTask(Task{}); // 清空对话框数据（添加新任务）
    if (m_addTaskDialog->exec() == QDialog::Accepted) {
        Task newTask = m_addTaskDialog->getTask();
        m_taskManager->addTask(newTask);
    }
}

void MainWindow::onEditTaskClicked()
{
    // 获取选中行
    QModelIndex selectedIndex = m_tableView->currentIndex();
    if (!selectedIndex.isValid()) {
        QMessageBox::warning(this, tr("提示"), tr("请先选择要编辑的任务！"));
        return;
    }

    // 获取任务ID并加载任务数据
    int taskId = m_taskModel->getTaskId(selectedIndex.row());
    QList<Task> allTasks = m_taskManager->getFilteredTasks(-1, -1, false);
    for (const Task &task : allTasks) {
        if (task.taskId == taskId) {
            m_addTaskDialog->setTask(task); // 设置对话框数据（编辑现有任务）
            if (m_addTaskDialog->exec() == QDialog::Accepted) {
                Task editedTask = m_addTaskDialog->getTask();
                editedTask.taskId = taskId;
                m_taskManager->editTask(editedTask);
            }
            break;
        }
    }
}

void MainWindow::onDeleteTaskClicked()
{
    QModelIndex selectedIndex = m_tableView->currentIndex();
    if (!selectedIndex.isValid()) {
        QMessageBox::warning(this, tr("提示"), tr("请先选择要删除的任务！"));
        return;
    }

    // 确认删除
    if (QMessageBox::question(this, tr("确认删除"), tr("是否确定删除选中的任务？"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    int taskId = m_taskModel->getTaskId(selectedIndex.row());
    m_taskManager->deleteTask(taskId);
}

void MainWindow::onMarkCompletedClicked()
{
    QModelIndex selectedIndex = m_tableView->currentIndex();
    if (!selectedIndex.isValid()) {
        QMessageBox::warning(this, tr("提示"), tr("请先选择要标记的任务！"));
        return;
    }

    int taskId = m_taskModel->getTaskId(selectedIndex.row());
    m_taskManager->markTaskCompleted(taskId, true);
}

void MainWindow::onExportCsvClicked()
{
    // 选择保存路径
    QString filePath = QFileDialog::getSaveFileName(this, tr("导出CSV报表"),
                                                    QDir::homePath(), tr("CSV文件 (*.csv)"));
    if (filePath.isEmpty()) return;

    // 确保文件后缀是.csv
    if (!filePath.endsWith(".csv", Qt::CaseInsensitive)) {
        filePath += ".csv";
    }

    // 获取当前筛选的任务列表
    int priority = m_cmbPriority->currentIndex() - 1; // 0=全部(-1),1=低(1),2=中(2),3=高(3)
    int categoryId = m_cmbCategory->currentData().toInt();
    bool isCompleted = m_cmbCompleted->currentIndex() == 2; // 0=全部,1=未完成(false),2=已完成(true)
    QList<Task> filteredTasks = m_taskManager->getFilteredTasks(priority, categoryId, isCompleted);

    // 导出CSV
    bool success = m_taskManager->exportTasksToCsv(filePath, filteredTasks);
    if (success) {
        QMessageBox::information(this, tr("导出成功"), tr("报表已导出至：\n%1").arg(filePath));
    } else {
        QMessageBox::critical(this, tr("导出失败"), tr("无法导出报表，请检查文件路径权限！"));
    }
}

void MainWindow::onFilterChanged()
{
    // 解析筛选条件
    int priority = m_cmbPriority->currentIndex() - 1; // 0=全部(-1),1=低(1),2=中(2),3=高(3)
    int categoryId = m_cmbCategory->currentData().toInt();
    bool isCompleted = m_cmbCompleted->currentIndex() == 2; // 0=全部(-1),1=未完成(false),2=已完成(true)

    // 全部筛选条件为“全部”时，加载未完成任务
    if (priority == -1 && categoryId == -1 && m_cmbCompleted->currentIndex() == 0) {
        QList<Task> tasks = m_taskManager->getFilteredTasks(-1, -1, false);
        m_taskModel->setTasks(tasks, m_taskManager->getCategories());
        statusBar()->showMessage(QString("当前显示 %1 条未完成任务").arg(tasks.size()));
        return;
    }

    // 按条件筛选
    QList<Task> filteredTasks = m_taskManager->getFilteredTasks(priority, categoryId, isCompleted);
    m_taskModel->setTasks(filteredTasks, m_taskManager->getCategories());
    statusBar()->showMessage(QString("筛选结果：%1 条任务").arg(filteredTasks.size()));
}

void MainWindow::onResetFilterClicked()
{
    // 重置所有筛选下拉框
    m_cmbPriority->setCurrentIndex(0);
    m_cmbCategory->setCurrentIndex(0);
    m_cmbCompleted->setCurrentIndex(0);

    // 刷新为未完成任务列表
    QList<Task> tasks = m_taskManager->getFilteredTasks(-1, -1, false);
    m_taskModel->setTasks(tasks, m_taskManager->getCategories());
    statusBar()->showMessage(tr("筛选已重置，显示所有未完成任务"), 2000);
}
