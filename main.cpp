#include <QApplication>
#include <QMainWindow>
#include <QTabWidget>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QMessageBox>
#include <QHeaderView>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QGroupBox>
#include <QDoubleValidator>
#include <QScrollArea>
#include <QFont>
// JSON持久化所需头文件
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDir>
// 定时器头文件
#include <QTimer>
// 新增：Qt颜色头文件（用于欠费标红）
#include <QColor>

// ===================== 数据层（Data Layer）=====================
// 卡信息结构体
struct Card {
    QString cardId;       // 卡号
    QString cardName;     // 卡名称
    double balance;       // 原始余额（未扣减实时消费）
    bool isActive;        // 是否激活（未注销）
    QDateTime createTime; // 创建时间
    // Card转JSON对象（序列化）
    QJsonObject toJson() const {
        QJsonObject obj;
        obj["cardId"] = cardId;
        obj["cardName"] = cardName;
        obj["balance"] = balance;
        obj["isActive"] = isActive;
        obj["createTime"] = createTime.toString("yyyy-MM-dd HH:mm:ss");
        return obj;
    }
    // JSON对象转Card（反序列化）
    static Card fromJson(const QJsonObject& obj) {
        Card card;
        card.cardId = obj["cardId"].toString();
        card.cardName = obj["cardName"].toString();
        card.balance = obj["balance"].toDouble();
        card.isActive = obj["isActive"].toBool();
        card.createTime = QDateTime::fromString(obj["createTime"].toString(), "yyyy-MM-dd HH:mm:ss");
        return card;
    }
};

// 计费标准结构体
struct RateStandard {
    QString standardId;   // 标准ID
    QString standardName; // 标准名称
    double ratePerHour;   // 每小时费率
    // RateStandard转JSON对象（序列化）
    QJsonObject toJson() const {
        QJsonObject obj;
        obj["standardId"] = standardId;
        obj["standardName"] = standardName;
        obj["ratePerHour"] = ratePerHour;
        return obj;
    }
    // JSON对象转RateStandard（反序列化）
    static RateStandard fromJson(const QJsonObject& obj) {
        RateStandard rs;
        rs.standardId = obj["standardId"].toString();
        rs.standardName = obj["standardName"].toString();
        rs.ratePerHour = obj["ratePerHour"].toDouble();
        return rs;
    }
};

// 消费记录结构体
struct ConsumptionRecord {
    QString cardId;               // 消费卡号
    QDateTime startTime;          // 上机时间
    QDateTime endTime;            // 下机时间
    double consumeAmount;         // 消费金额
    QString rateStandardId;       // 计费标准ID
    bool isFinished;              // 是否下机（完成消费）
    // ConsumptionRecord转JSON对象（序列化）
    QJsonObject toJson() const {
        QJsonObject obj;
        obj["cardId"] = cardId;
        obj["startTime"] = startTime.toString("yyyy-MM-dd HH:mm:ss");
        obj["endTime"] = endTime.toString("yyyy-MM-dd HH:mm:ss");
        obj["consumeAmount"] = consumeAmount;
        obj["rateStandardId"] = rateStandardId;
        obj["isFinished"] = isFinished;
        return obj;
    }
    // JSON对象转ConsumptionRecord（反序列化）
    static ConsumptionRecord fromJson(const QJsonObject& obj) {
        ConsumptionRecord cr;
        cr.cardId = obj["cardId"].toString();
        cr.startTime = QDateTime::fromString(obj["startTime"].toString(), "yyyy-MM-dd HH:mm:ss");
        cr.endTime = QDateTime::fromString(obj["endTime"].toString(), "yyyy-MM-dd HH:mm:ss");
        cr.consumeAmount = obj["consumeAmount"].toDouble();
        cr.rateStandardId = obj["rateStandardId"].toString();
        cr.isFinished = obj["isFinished"].toBool();
        return cr;
    }
};

// 全局数据读写工具（封装JSON文件操作，路径为程序同目录billing_data.json）
const QString DATA_FILE = QDir::currentPath() + "/billing_data.json";
// 保存所有数据到JSON文件
void saveAllData(const QMap<QString, Card>& cardMap, 
                 const QMap<QString, RateStandard>& rateMap, 
                 const QList<ConsumptionRecord>& consumeRecords) {
    QJsonObject rootObj;
    // 卡信息转JSON数组
    QJsonArray cardArray;
    for (const auto& card : cardMap) cardArray.append(card.toJson());
    rootObj["cards"] = cardArray;
    // 计费标准转JSON数组
    QJsonArray rateArray;
    for (const auto& rate : rateMap) rateArray.append(rate.toJson());
    rootObj["rates"] = rateArray;
    // 消费记录转JSON数组
    QJsonArray recordArray;
    for (const auto& record : consumeRecords) recordArray.append(record.toJson());
    rootObj["records"] = recordArray;

    // 写入文件
    QFile file(DATA_FILE);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return;
    file.write(QJsonDocument(rootObj).toJson(QJsonDocument::Indented));
    file.close();
}

// 从JSON文件加载所有数据
void loadAllData(QMap<QString, Card>& cardMap, 
                 QMap<QString, RateStandard>& rateMap, 
                 QList<ConsumptionRecord>& consumeRecords) {
    QFile file(DATA_FILE);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    // 解析JSON
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) return;
    QJsonObject rootObj = doc.object();

    // 加载卡信息
    QJsonArray cardArray = rootObj["cards"].toArray();
    for (const auto& val : cardArray) cardMap[val.toObject()["cardId"].toString()] = Card::fromJson(val.toObject());
    // 加载计费标准
    QJsonArray rateArray = rootObj["rates"].toArray();
    for (const auto& val : rateArray) rateMap[val.toObject()["standardId"].toString()] = RateStandard::fromJson(val.toObject());
    // 加载消费记录
    QJsonArray recordArray = rootObj["records"].toArray();
    for (const auto& val : recordArray) consumeRecords.append(ConsumptionRecord::fromJson(val.toObject()));
}

// 数据管理器（单例模式，全局唯一）
class DataManager {
public:
    static DataManager& getInstance() {
        static DataManager instance; // 静态局部变量，保证单例，析构时自动调用~DataManager()
        return instance;
    }
    // ===== 卡管理 =====
    bool addCard(const QString& cardId, const QString& cardName, double initBalance = 0.0) {
        if (cardMap.contains(cardId) || cardId.isEmpty() || cardName.isEmpty()) return false;
        Card card;
        card.cardId = cardId;
        card.cardName = cardName;
        card.balance = initBalance;
        card.isActive = true;
        card.createTime = QDateTime::currentDateTime();
        cardMap[cardId] = card;
        return true;
    }
    bool cancelCard(const QString& cardId) {
        if (!cardMap.contains(cardId) || !cardMap[cardId].isActive) return false;
        cardMap[cardId].isActive = false;
        return true;
    }
    Card* queryCard(const QString& cardId) {
        if (cardMap.contains(cardId)) return &cardMap[cardId];
        return nullptr;
    }
    QMap<QString, Card>& getAllCards() { return cardMap; }
    // ===== 计费标准管理 =====
    bool addRateStandard(const QString& standardId, const QString& standardName, double ratePerHour) {
        if (rateMap.contains(standardId) || standardId.isEmpty() || standardName.isEmpty() || ratePerHour < 0) return false;
        RateStandard rs;
        rs.standardId = standardId;
        rs.standardName = standardName;
        rs.ratePerHour = ratePerHour;
        rateMap[standardId] = rs;
        return true;
    }
    bool modifyRateStandard(const QString& standardId, double newRate) {
        if (!rateMap.contains(standardId) || newRate < 0) return false;
        rateMap[standardId].ratePerHour = newRate;
        return true;
    }
    RateStandard* queryRateStandard(const QString& standardId) {
        if (rateMap.contains(standardId)) return &rateMap[standardId];
        return nullptr;
    }
    QMap<QString, RateStandard>& getAllRateStandards() { return rateMap; }
    // ===== 计费管理（上机/下机）=====
    bool loginCard(const QString& cardId, const QString& standardId) {
        Card* card = queryCard(cardId);
        RateStandard* rs = queryRateStandard(standardId);
        if (!card || !rs || !card->isActive || card->balance <= 0 || loginMap.contains(cardId)) return false;
        ConsumptionRecord cr;
        cr.cardId = cardId;
        cr.startTime = QDateTime::currentDateTime();
        cr.endTime = QDateTime();
        cr.consumeAmount = 0.0;
        cr.rateStandardId = standardId;
        cr.isFinished = false;
        loginMap[cardId] = cr;
        return true;
    }
    // 强制下机接口（供UI层定时器调用）
    bool forceLogoutCard(const QString& cardId, QString& tipMsg) {
        if (!loginMap.contains(cardId)) {
            tipMsg = "卡号未上机，无需强制下机！";
            return false;
        }
        ConsumptionRecord& cr = loginMap[cardId];
        Card* card = queryCard(cardId);
        RateStandard* rs = queryRateStandard(cr.rateStandardId);
        if (!card || !rs) {
            tipMsg = "卡信息或计费标准异常！";
            return false;
        }
        // 计算实时消费时长和金额
        qint64 seconds = cr.startTime.secsTo(QDateTime::currentDateTime());
        double hours = seconds / 3600.0;
        double consumeAmount = hours * rs->ratePerHour;
        // 余额不足时，扣至0，记录实际消费金额
        double actualConsume = consumeAmount;
        if (card->balance < consumeAmount) {
            actualConsume = card->balance;
        }
        // 扣减余额
        card->balance -= actualConsume;
        // 完善消费记录
        cr.endTime = QDateTime::currentDateTime();
        cr.consumeAmount = actualConsume;
        cr.isFinished = true;
        // 保存消费记录并移除登录状态
        consumeRecords.append(cr);
        loginMap.remove(cardId);
        // 生成提醒信息
        tipMsg = QString("【强制下机提醒】\n卡号：%1\n卡名称：%2\n余额已用尽，已自动下机！\n实际消费：%3 元\n当前余额：0.00 元")
                 .arg(cardId).arg(card->cardName).arg(actualConsume, 0, 'f', 2);
        return true;
    }
    // 原有下机接口
    bool logoutCard(const QString& cardId) {
        if (!loginMap.contains(cardId)) return false;
        ConsumptionRecord& cr = loginMap[cardId];
        Card* card = queryCard(cardId);
        RateStandard* rs = queryRateStandard(cr.rateStandardId);
        if (!card || !rs) return false;
        // 计算消费时长（秒）和金额
        qint64 seconds = cr.startTime.secsTo(QDateTime::currentDateTime());
        double hours = seconds / 3600.0;
        double consumeAmount = hours * rs->ratePerHour;
        // 余额不足时扣至0
        if (card->balance < consumeAmount) consumeAmount = card->balance;
        
        card->balance -= consumeAmount;
        cr.endTime = QDateTime::currentDateTime();
        cr.consumeAmount = consumeAmount;
        cr.isFinished = true;
        // 保存消费记录并移除登录状态
        consumeRecords.append(cr);
        loginMap.remove(cardId);
        return true;
    }
    QMap<QString, ConsumptionRecord>& getLoginCards() { return loginMap; }
    // ===== 费用管理（充值/退费）=====
    bool rechargeCard(const QString& cardId, double amount) {
        Card* card = queryCard(cardId);
        if (!card || !card->isActive || amount <= 0) return false;
        card->balance += amount;
        return true;
    }
    bool refundCard(const QString& cardId, double amount) {
        Card* card = queryCard(cardId);
        if (!card || !card->isActive || amount <= 0 || card->balance < amount) return false;
        card->balance -= amount;
        return true;
    }
    // ===== 查询统计 =====
    QList<ConsumptionRecord> queryConsumeRecords(const QString& cardId = "") {
        QList<ConsumptionRecord> result;
        for (auto& cr : consumeRecords) {
            if (cardId.isEmpty() || cr.cardId == cardId) {
                result.append(cr);
            }
        }
        return result;
    }
    double calculateTotalRevenue() {
        double total = 0.0;
        for (auto& cr : consumeRecords) {
            total += cr.consumeAmount;
        }
        return total;
    }

    // 析构函数（程序关闭时自动保存数据）
    ~DataManager() {
        saveAllData(cardMap, rateMap, consumeRecords);
    }

private:
    // 构造函数（程序启动时自动加载数据）
    DataManager() {
        loadAllData(cardMap, rateMap, consumeRecords);
        // 初始化默认计费标准
        if (rateMap.isEmpty()) {
            addRateStandard("001", "普通区", 5.0);
            addRateStandard("002", "VIP区", 10.0);
        }
    }

    DataManager(const DataManager&) = delete;
    DataManager& operator=(const DataManager&) = delete;
    QMap<QString, Card> cardMap;                  // 卡号 -> 卡信息
    QMap<QString, RateStandard> rateMap;          // 标准ID -> 计费标准
    QMap<QString, ConsumptionRecord> loginMap;    // 登录中的卡号 -> 消费记录（临时，不保存）
    QList<ConsumptionRecord> consumeRecords;      // 所有消费记录（永久保存）
};

// ========== 计算上机卡的实时剩余余额（移到DataManager之后）==========
double calculateRealTimeBalance(const QString& cardId) {
    DataManager& dm = DataManager::getInstance();
    Card* card = dm.queryCard(cardId);
    if (!card) return 0.0;

    // 非上机卡，直接返回原始余额
    QMap<QString, ConsumptionRecord>& loginMap = dm.getLoginCards();
    if (!loginMap.contains(cardId)) {
        return card->balance;
    }

    // 上机卡：计算实时消费，返回剩余余额
    ConsumptionRecord& cr = loginMap[cardId];
    RateStandard* rs = dm.queryRateStandard(cr.rateStandardId);
    if (!rs) return card->balance;

    qint64 seconds = cr.startTime.secsTo(QDateTime::currentDateTime());
    double hours = seconds / 3600.0;
    double realTimeConsume = hours * rs->ratePerHour;
    double realTimeBalance = card->balance - realTimeConsume;

    // 剩余余额≤0时，返回0（避免显示负数）
    return realTimeBalance > 0 ? realTimeBalance : 0.0;
}

// ===================== 业务逻辑层（Business Layer）=====================
// 封装核心业务逻辑，简化UI层调用
class BusinessLogic {
public:
    static BusinessLogic& getInstance() {
        static BusinessLogic instance;
        return instance;
    }
    // 卡管理
    QString addCard(const QString& cardId, const QString& cardName, double initBalance) {
        if (DataManager::getInstance().addCard(cardId, cardName, initBalance)) {
            return "添加卡片成功！";
        } else {
            return "添加失败：卡号已存在或信息为空！";
        }
    }
    QString cancelCard(const QString& cardId) {
        if (DataManager::getInstance().cancelCard(cardId)) {
            return "注销卡片成功！";
        } else {
            return "注销失败：卡号不存在或已注销！";
        }
    }
    QString queryCardInfo(const QString& cardId, QString& cardName, double& balance, bool& isActive) {
        Card* card = DataManager::getInstance().queryCard(cardId);
        if (card) {
            cardName = card->cardName;
            balance = calculateRealTimeBalance(cardId); // 改用实时余额
            isActive = card->isActive;
            return "查询成功！";
        } else {
            return "查询失败：卡号不存在！";
        }
    }
    // 计费标准管理
    QString addRateStandard(const QString& standardId, const QString& standardName, double rate) {
        if (DataManager::getInstance().addRateStandard(standardId, standardName, rate)) {
            return "添加计费标准成功！";
        } else {
            return "添加失败：ID已存在/信息为空/费率为负！";
        }
    }
    QString modifyRateStandard(const QString& standardId, double newRate) {
        if (DataManager::getInstance().modifyRateStandard(standardId, newRate)) {
            return "修改计费标准成功！";
        } else {
            return "修改失败：ID不存在/费率为负！";
        }
    }
    // 上机/下机
    QString loginCard(const QString& cardId, const QString& standardId) {
        if (DataManager::getInstance().loginCard(cardId, standardId)) {
            return "上机成功！";
        } else {
            return "上机失败：卡号/标准不存在/卡已注销/余额不足/已上机！";
        }
    }
    // 强制下机接口
    QString forceLogoutCard(const QString& cardId) {
        QString tipMsg;
        if (DataManager::getInstance().forceLogoutCard(cardId, tipMsg)) {
            return tipMsg;
        } else {
            return "强制下机失败：" + tipMsg;
        }
    }
    // 原有下机接口
    QString logoutCard(const QString& cardId) {
        if (DataManager::getInstance().logoutCard(cardId)) {
            return "下机成功！";
        } else {
            return "下机失败：卡号未上机或信息异常！";
        }
    }
    // 充值/退费
    QString rechargeCard(const QString& cardId, double amount) {
        if (DataManager::getInstance().rechargeCard(cardId, amount)) {
            return QString("充值成功！当前余额：%1 元").arg(calculateRealTimeBalance(cardId));
        } else {
            return "充值失败：卡号不存在/已注销/金额为负！";
        }
    }
    QString refundCard(const QString& cardId, double amount) {
        if (DataManager::getInstance().refundCard(cardId, amount)) {
            return QString("退费成功！当前余额：%1 元").arg(calculateRealTimeBalance(cardId));
        } else {
            return "退费失败：卡号不存在/已注销/金额为负/余额不足！";
        }
    }
    // 查询统计
    QList<ConsumptionRecord> getConsumeRecords(const QString& cardId = "") {
        return DataManager::getInstance().queryConsumeRecords(cardId);
    }
    double getTotalRevenue() {
        return DataManager::getInstance().calculateTotalRevenue();
    }
};

// ===================== 表示层（UI Layer）=====================
// 主窗口类（纯代码布局，无Qt Creator依赖）
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr) : QMainWindow(parent) {
        // 窗口基础设置
        setWindowTitle("计费管理系统3.0");
        setMinimumSize(1000, 700);
        QFont font("Microsoft YaHei", 10);
        setFont(font);
        // 核心容器：标签页（TabWidget）
        QTabWidget* tabWidget = new QTabWidget(this);
        setCentralWidget(tabWidget);
        // 1. 卡管理标签页
        tabWidget->addTab(createCardManageTab(), "卡管理");
        // 2. 计费标准管理标签页
        tabWidget->addTab(createRateManageTab(), "计费标准管理");
        // 3. 计费管理（上机/下机）标签页
        tabWidget->addTab(createBillingManageTab(), "计费管理");
        // 4. 费用管理（充值/退费）标签页
        tabWidget->addTab(createFeeManageTab(), "费用管理");
        // 5. 查询统计标签页
        tabWidget->addTab(createQueryStatTab(), "查询统计");

        // ========== 定时器配置 ==========
        // 1. 余额检测定时器（强制下机）
        balanceCheckTimer = new QTimer(this);
        balanceCheckTimer->setInterval(1000); 
        connect(balanceCheckTimer, &QTimer::timeout, this, &MainWindow::onBalanceCheckTimer);
        balanceCheckTimer->start();

        // 2. 卡片列表刷新定时器（每秒更新余额+状态）
        cardTableRefreshTimer = new QTimer(this);
        cardTableRefreshTimer->setInterval(1000); // 1秒刷新一次
        connect(cardTableRefreshTimer, &QTimer::timeout, this, &MainWindow::refreshCardTable);
        cardTableRefreshTimer->start();
    }

    // 析构函数：停止定时器
    ~MainWindow() {
        balanceCheckTimer->stop();
        cardTableRefreshTimer->stop();
        delete balanceCheckTimer;
        delete cardTableRefreshTimer;
    }

private:
    // 定时器对象
    QTimer* balanceCheckTimer;
    QTimer* cardTableRefreshTimer;

    // ========== 1. 卡管理界面 ==========
    QWidget* createCardManageTab() {
        QWidget* widget = new QWidget();
        QVBoxLayout* mainLayout = new QVBoxLayout(widget);
        // 分组1：添加卡
        QGroupBox* addCardGroup = new QGroupBox("添加卡片");
        QHBoxLayout* addLayout = new QHBoxLayout(addCardGroup);
        addLayout->addWidget(new QLabel("卡号："));
        leAddCardId = new QLineEdit();
        leAddCardId->setPlaceholderText("输入卡号（如：C001）");
        addLayout->addWidget(leAddCardId);
        addLayout->addWidget(new QLabel("卡名称："));
        leAddCardName = new QLineEdit();
        leAddCardName->setPlaceholderText("输入卡名称（如：张三的卡）");
        addLayout->addWidget(leAddCardName);
        addLayout->addWidget(new QLabel("初始余额："));
        leAddCardBalance = new QLineEdit();
        leAddCardBalance->setPlaceholderText("输入初始余额（默认0）");
        leAddCardBalance->setValidator(new QDoubleValidator(0, 99999, 2, this));
        addLayout->addWidget(leAddCardBalance);
        btnAddCard = new QPushButton("添加");
        addLayout->addWidget(btnAddCard);
        // 分组2：注销卡
        QGroupBox* cancelCardGroup = new QGroupBox("注销卡片");
        QHBoxLayout* cancelLayout = new QHBoxLayout(cancelCardGroup);
        cancelLayout->addWidget(new QLabel("卡号："));
        leCancelCardId = new QLineEdit();
        leCancelCardId->setPlaceholderText("输入要注销的卡号");
        cancelLayout->addWidget(leCancelCardId);
        btnCancelCard = new QPushButton("注销");
        cancelLayout->addWidget(btnCancelCard);
        // 分组3：查询卡
        QGroupBox* queryCardGroup = new QGroupBox("查询卡片");
        QHBoxLayout* queryLayout = new QHBoxLayout(queryCardGroup);
        queryLayout->addWidget(new QLabel("卡号："));
        leQueryCardId = new QLineEdit();
        leQueryCardId->setPlaceholderText("输入要查询的卡号");
        queryLayout->addWidget(leQueryCardId);
        btnQueryCard = new QPushButton("查询");
        queryLayout->addWidget(btnQueryCard);
        lblCardResult = new QLabel("查询结果：");
        queryLayout->addWidget(lblCardResult);
        // 分组4：卡片列表
        QGroupBox* cardListGroup = new QGroupBox("所有卡片列表（实时余额）");
        QVBoxLayout* listLayout = new QVBoxLayout(cardListGroup);
        tableCards = new QTableWidget();
        tableCards->setColumnCount(4);
        tableCards->setHorizontalHeaderLabels({"卡号", "卡名称", "实时余额（元）", "状态"});
        tableCards->horizontalHeader()->setStretchLastSection(true);
        tableCards->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        listLayout->addWidget(tableCards);
        // 组装布局
        mainLayout->addWidget(addCardGroup);
        mainLayout->addWidget(cancelCardGroup);
        mainLayout->addWidget(queryCardGroup);
        mainLayout->addWidget(cardListGroup);
        // 绑定按钮事件
        connect(btnAddCard, &QPushButton::clicked, this, &MainWindow::onAddCardClicked);
        connect(btnCancelCard, &QPushButton::clicked, this, &MainWindow::onCancelCardClicked);
        connect(btnQueryCard, &QPushButton::clicked, this, &MainWindow::onQueryCardClicked);
        // 初始化卡片列表
        refreshCardTable();
        return widget;
    }
    // ========== 2. 计费标准管理界面 ==========
    QWidget* createRateManageTab() {
        QWidget* widget = new QWidget();
        QVBoxLayout* mainLayout = new QVBoxLayout(widget);
        // 分组1：添加计费标准
        QGroupBox* addRateGroup = new QGroupBox("添加计费标准");
        QHBoxLayout* addLayout = new QHBoxLayout(addRateGroup);
        addLayout->addWidget(new QLabel("标准ID："));
        leAddRateId = new QLineEdit();
        leAddRateId->setPlaceholderText("输入标准ID（如：003）");
        addLayout->addWidget(leAddRateId);
        addLayout->addWidget(new QLabel("标准名称："));
        leAddRateName = new QLineEdit();
        leAddRateName->setPlaceholderText("输入标准名称（如：电竞区）");
        addLayout->addWidget(leAddRateName);
        addLayout->addWidget(new QLabel("每小时费率："));
        leAddRateValue = new QLineEdit();
        leAddRateValue->setPlaceholderText("输入费率（元/小时）");
        leAddRateValue->setValidator(new QDoubleValidator(0, 999, 2, this));
        addLayout->addWidget(leAddRateValue);
        btnAddRate = new QPushButton("添加");
        addLayout->addWidget(btnAddRate);
        // 分组2：修改计费标准
        QGroupBox* modifyRateGroup = new QGroupBox("修改计费标准");
        QHBoxLayout* modifyLayout = new QHBoxLayout(modifyRateGroup);
        modifyLayout->addWidget(new QLabel("标准ID："));
        leModifyRateId = new QLineEdit();
        leModifyRateId->setPlaceholderText("输入要修改的标准ID");
        modifyLayout->addWidget(leModifyRateId);
        modifyLayout->addWidget(new QLabel("新费率："));
        leModifyRateValue = new QLineEdit();
        leModifyRateValue->setPlaceholderText("输入新费率（元/小时）");
        leModifyRateValue->setValidator(new QDoubleValidator(0, 999, 2, this));
        modifyLayout->addWidget(leModifyRateValue);
        btnModifyRate = new QPushButton("修改");
        modifyLayout->addWidget(btnModifyRate);
        // 分组3：计费标准列表
        QGroupBox* rateListGroup = new QGroupBox("所有计费标准");
        QVBoxLayout* listLayout = new QVBoxLayout(rateListGroup);
        tableRates = new QTableWidget();
        tableRates->setColumnCount(3);
        tableRates->setHorizontalHeaderLabels({"标准ID", "标准名称", "费率（元/小时）"});
        tableRates->horizontalHeader()->setStretchLastSection(true);
        tableRates->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        listLayout->addWidget(tableRates);
        // 组装布局
        mainLayout->addWidget(addRateGroup);
        mainLayout->addWidget(modifyRateGroup);
        mainLayout->addWidget(rateListGroup);
        // 绑定按钮事件
        connect(btnAddRate, &QPushButton::clicked, this, &MainWindow::onAddRateClicked);
        connect(btnModifyRate, &QPushButton::clicked, this, &MainWindow::onModifyRateClicked);
        // 初始化费率列表
        refreshRateTable();
        return widget;
    }
    // ========== 3. 计费管理（上机/下机）界面 ==========
    QWidget* createBillingManageTab() {
        QWidget* widget = new QWidget();
        QVBoxLayout* mainLayout = new QVBoxLayout(widget);
        // 分组1：上机
        QGroupBox* loginGroup = new QGroupBox("上机操作");
        QHBoxLayout* loginLayout = new QHBoxLayout(loginGroup);
        loginLayout->addWidget(new QLabel("卡号："));
        leLoginCardId = new QLineEdit();
        leLoginCardId->setPlaceholderText("输入要上机的卡号");
        loginLayout->addWidget(leLoginCardId);
        loginLayout->addWidget(new QLabel("计费标准ID："));
        leLoginRateId = new QLineEdit();
        leLoginRateId->setPlaceholderText("输入计费标准ID（如：001）");
        loginLayout->addWidget(leLoginRateId);
        btnLogin = new QPushButton("上机");
        loginLayout->addWidget(btnLogin);
        // 分组2：下机
        QGroupBox* logoutGroup = new QGroupBox("下机操作");
        QHBoxLayout* logoutLayout = new QHBoxLayout(logoutGroup);
        logoutLayout->addWidget(new QLabel("卡号："));
        leLogoutCardId = new QLineEdit();
        leLogoutCardId->setPlaceholderText("输入要下机的卡号");
        logoutLayout->addWidget(leLogoutCardId);
        btnLogout = new QPushButton("下机");
        logoutLayout->addWidget(btnLogout);
        // 分组3：当前上机列表
        QGroupBox* loginListGroup = new QGroupBox("当前上机列表");
        QVBoxLayout* listLayout = new QVBoxLayout(loginListGroup);
        tableLogin = new QTableWidget();
        tableLogin->setColumnCount(4);
        tableLogin->setHorizontalHeaderLabels({"卡号", "计费标准ID", "上机时间", "状态"});
        tableLogin->horizontalHeader()->setStretchLastSection(true);
        tableLogin->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        listLayout->addWidget(tableLogin);
        // 组装布局
        mainLayout->addWidget(loginGroup);
        mainLayout->addWidget(logoutGroup);
        mainLayout->addWidget(loginListGroup);
        // 绑定按钮事件
        connect(btnLogin, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
        connect(btnLogout, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);
        // 初始化上机列表
        refreshLoginTable();
        return widget;
    }
    // ========== 4. 费用管理（充值/退费）界面 ==========
    QWidget* createFeeManageTab() {
        QWidget* widget = new QWidget();
        QVBoxLayout* mainLayout = new QVBoxLayout(widget);
        // 分组1：充值
        QGroupBox* rechargeGroup = new QGroupBox("充值操作");
        QHBoxLayout* rechargeLayout = new QHBoxLayout(rechargeGroup);
        rechargeLayout->addWidget(new QLabel("卡号："));
        leRechargeCardId = new QLineEdit();
        leRechargeCardId->setPlaceholderText("输入要充值的卡号");
        rechargeLayout->addWidget(leRechargeCardId);
        rechargeLayout->addWidget(new QLabel("充值金额："));
        leRechargeAmount = new QLineEdit();
        leRechargeAmount->setPlaceholderText("输入充值金额（元）");
        leRechargeAmount->setValidator(new QDoubleValidator(0, 99999, 2, this));
        rechargeLayout->addWidget(leRechargeAmount);
        btnRecharge = new QPushButton("充值");
        rechargeLayout->addWidget(btnRecharge);
        // 分组2：退费
        QGroupBox* refundGroup = new QGroupBox("退费操作");
        QHBoxLayout* refundLayout = new QHBoxLayout(refundGroup);
        refundLayout->addWidget(new QLabel("卡号："));
        leRefundCardId = new QLineEdit();
        leRefundCardId->setPlaceholderText("输入要退费的卡号");
        refundLayout->addWidget(leRefundCardId);
        refundLayout->addWidget(new QLabel("退费金额："));
        leRefundAmount = new QLineEdit();
        leRefundAmount->setPlaceholderText("输入退费金额（元）");
        leRefundAmount->setValidator(new QDoubleValidator(0, 99999, 2, this));
        refundLayout->addWidget(leRefundAmount);
        btnRefund = new QPushButton("退费");
        refundLayout->addWidget(btnRefund);
        // 组装布局
        mainLayout->addWidget(rechargeGroup);
        mainLayout->addWidget(refundGroup);
        // 绑定按钮事件
        connect(btnRecharge, &QPushButton::clicked, this, &MainWindow::onRechargeClicked);
        connect(btnRefund, &QPushButton::clicked, this, &MainWindow::onRefundClicked);
        return widget;
    }
    // ========== 5. 查询统计界面 ==========
    QWidget* createQueryStatTab() {
        QWidget* widget = new QWidget();
        QVBoxLayout* mainLayout = new QVBoxLayout(widget);
        // 分组1：查询消费记录
        QGroupBox* queryRecordGroup = new QGroupBox("查询消费记录");
        QHBoxLayout* queryRecordLayout = new QHBoxLayout(queryRecordGroup);
        queryRecordLayout->addWidget(new QLabel("卡号（为空查所有）："));
        leQueryRecordCardId = new QLineEdit();
        leQueryRecordCardId->setPlaceholderText("输入卡号（为空查询所有记录）");
        queryRecordLayout->addWidget(leQueryRecordCardId);
        btnQueryRecord = new QPushButton("查询记录");
        queryRecordLayout->addWidget(btnQueryRecord);
        // 分组2：统计总营业额
        QGroupBox* statRevenueGroup = new QGroupBox("统计总营业额");
        QHBoxLayout* statRevenueLayout = new QHBoxLayout(statRevenueGroup);
        lblTotalRevenue = new QLabel("总营业额：0.00 元");
        QFont font = lblTotalRevenue->font();
        font.setBold(true);
        font.setPointSize(12);
        lblTotalRevenue->setFont(font);
        statRevenueLayout->addWidget(lblTotalRevenue);
        btnStatRevenue = new QPushButton("刷新统计");
        statRevenueLayout->addWidget(btnStatRevenue);
        // 分组3：消费记录列表
        QGroupBox* recordListGroup = new QGroupBox("消费记录列表");
        QVBoxLayout* listLayout = new QVBoxLayout(recordListGroup);
        tableRecords = new QTableWidget();
        tableRecords->setColumnCount(5);
        tableRecords->setHorizontalHeaderLabels({"卡号", "上机时间", "下机时间", "消费金额（元）", "计费标准ID"});
        tableRecords->horizontalHeader()->setStretchLastSection(true);
        tableRecords->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        listLayout->addWidget(tableRecords);
        // 组装布局
        mainLayout->addWidget(queryRecordGroup);
        mainLayout->addWidget(statRevenueGroup);
        mainLayout->addWidget(recordListGroup);
        // 绑定按钮事件
        connect(btnQueryRecord, &QPushButton::clicked, this, &MainWindow::onQueryRecordClicked);
        connect(btnStatRevenue, &QPushButton::clicked, this, &MainWindow::onStatRevenueClicked);
        // 初始化统计
        onStatRevenueClicked();
        return widget;
    }

private slots:
    // ========== 余额检测定时器槽函数（强制下机）==========
    void onBalanceCheckTimer() {
        DataManager& dm = DataManager::getInstance();
        QMap<QString, ConsumptionRecord>& loginMap = dm.getLoginCards();
        if (loginMap.isEmpty()) return;

        // 遍历所有上机卡，检测余额
        QList<QString> needForceLogout;
        for (auto it = loginMap.begin(); it != loginMap.end(); ++it) {
            QString cardId = it.key();
            double realTimeBalance = calculateRealTimeBalance(cardId);
            // 实时余额≤0，标记强制下机
            if (realTimeBalance <= 0) {
                needForceLogout.append(cardId);
            }
        }

        // 执行强制下机
        for (const QString& cardId : needForceLogout) {
            QString result = BusinessLogic::getInstance().forceLogoutCard(cardId);
            QMessageBox::warning(this, "余额用尽", result);
            refreshLoginTable();
            refreshCardTable();
            onStatRevenueClicked();
        }
    }

    // ========== 卡管理按钮事件 ==========
    void onAddCardClicked() {
        QString cardId = leAddCardId->text().trimmed();
        QString cardName = leAddCardName->text().trimmed();
        double balance = leAddCardBalance->text().toDouble();
        QString result = BusinessLogic::getInstance().addCard(cardId, cardName, balance);
        QMessageBox::information(this, "提示", result);
        refreshCardTable();
        leAddCardId->clear();
        leAddCardName->clear();
        leAddCardBalance->clear();
    }
    void onCancelCardClicked() {
        QString cardId = leCancelCardId->text().trimmed();
        QString result = BusinessLogic::getInstance().cancelCard(cardId);
        QMessageBox::information(this, "提示", result);
        refreshCardTable();
        leCancelCardId->clear();
    }
    void onQueryCardClicked() {
        QString cardId = leQueryCardId->text().trimmed();
        QString cardName;
        double balance = 0.0;
        bool isActive = false;
        QString result = BusinessLogic::getInstance().queryCardInfo(cardId, cardName, balance, isActive);
        if (result.contains("成功")) {
            QString status = isActive ? (balance > 0 ? "正常" : "欠费") : "已注销";
            lblCardResult->setText(QString("查询结果：卡号=%1，名称=%2，实时余额=%3 元，状态=%4")
                                   .arg(cardId).arg(cardName).arg(balance, 0, 'f', 2).arg(status));
        } else {
            lblCardResult->setText("查询结果：" + result);
        }
        leQueryCardId->clear();
    }
    // ========== 计费标准管理按钮事件 ==========
    void onAddRateClicked() {
        QString rateId = leAddRateId->text().trimmed();
        QString rateName = leAddRateName->text().trimmed();
        double rateValue = leAddRateValue->text().toDouble();
        QString result = BusinessLogic::getInstance().addRateStandard(rateId, rateName, rateValue);
        QMessageBox::information(this, "提示", result);
        refreshRateTable();
        leAddRateId->clear();
        leAddRateName->clear();
        leAddRateValue->clear();
    }
    void onModifyRateClicked() {
        QString rateId = leModifyRateId->text().trimmed();
        double newRate = leModifyRateValue->text().toDouble();
        QString result = BusinessLogic::getInstance().modifyRateStandard(rateId, newRate);
        QMessageBox::information(this, "提示", result);
        refreshRateTable();
        leModifyRateId->clear();
        leModifyRateValue->clear();
    }
    // ========== 计费管理按钮事件 ==========
    void onLoginClicked() {
        QString cardId = leLoginCardId->text().trimmed();
        QString rateId = leLoginRateId->text().trimmed();
        QString result = BusinessLogic::getInstance().loginCard(cardId, rateId);
        QMessageBox::information(this, "提示", result);
        refreshLoginTable();
        refreshCardTable();
        leLoginCardId->clear();
        leLoginRateId->clear();
    }
    void onLogoutClicked() {
        QString cardId = leLogoutCardId->text().trimmed();
        QString result = BusinessLogic::getInstance().logoutCard(cardId);
        QMessageBox::information(this, "提示", result);
        refreshLoginTable();
        refreshCardTable();
        leLogoutCardId->clear();
    }
    // ========== 费用管理按钮事件 ==========
    void onRechargeClicked() {
        QString cardId = leRechargeCardId->text().trimmed();
        double amount = leRechargeAmount->text().toDouble();
        QString result = BusinessLogic::getInstance().rechargeCard(cardId, amount);
        QMessageBox::information(this, "提示", result);
        refreshCardTable();
        leRechargeCardId->clear();
        leRechargeAmount->clear();
    }
    void onRefundClicked() {
        QString cardId = leRefundCardId->text().trimmed();
        double amount = leRefundAmount->text().toDouble();
        QString result = BusinessLogic::getInstance().refundCard(cardId, amount);
        QMessageBox::information(this, "提示", result);
        refreshCardTable();
        leRefundCardId->clear();
        leRefundAmount->clear();
    }
    // ========== 查询统计按钮事件 ==========
    void onQueryRecordClicked() {
        QString cardId = leQueryRecordCardId->text().trimmed();
        QList<ConsumptionRecord> records = BusinessLogic::getInstance().getConsumeRecords(cardId);
        refreshRecordTable(records);
        leQueryRecordCardId->clear();
    }
    void onStatRevenueClicked() {
        double total = BusinessLogic::getInstance().getTotalRevenue();
        lblTotalRevenue->setText(QString("总营业额：%1 元").arg(total, 0, 'f', 2));
    }
    // ========== 表格刷新辅助函数 ==========
    void refreshCardTable() {
        QMap<QString, Card>& cards = DataManager::getInstance().getAllCards();
        tableCards->setRowCount(0);
        for (auto it = cards.begin(); it != cards.end(); ++it) {
            int row = tableCards->rowCount();
            tableCards->insertRow(row);
            // 卡号、卡名称
            tableCards->setItem(row, 0, new QTableWidgetItem(it->cardId));
            tableCards->setItem(row, 1, new QTableWidgetItem(it->cardName));
            
            // 实时余额（核心修改）
            double realTimeBalance = calculateRealTimeBalance(it->cardId);
            tableCards->setItem(row, 2, new QTableWidgetItem(QString::number(realTimeBalance, 'f', 2)));
            
            // 状态（核心修改：欠费/正常/已注销）
            QString status;
            if (!it->isActive) {
                status = "已注销";
            } else if (realTimeBalance <= 0) {
                status = "欠费";
                // 欠费状态文字标红（可选美化）
                QTableWidgetItem* statusItem = new QTableWidgetItem(status);
                statusItem->setForeground(QColor(255, 0, 0)); // 红色
                tableCards->setItem(row, 3, statusItem);
                continue;
            } else {
                status = "正常";
            }
            tableCards->setItem(row, 3, new QTableWidgetItem(status));
        }
    }
    void refreshRateTable() {
        QMap<QString, RateStandard>& rates = DataManager::getInstance().getAllRateStandards();
        tableRates->setRowCount(0);
        for (auto it = rates.begin(); it != rates.end(); ++it) {
            int row = tableRates->rowCount();
            tableRates->insertRow(row);
            tableRates->setItem(row, 0, new QTableWidgetItem(it->standardId));
            tableRates->setItem(row, 1, new QTableWidgetItem(it->standardName));
            tableRates->setItem(row, 2, new QTableWidgetItem(QString::number(it->ratePerHour, 'f', 2)));
        }
    }
    void refreshLoginTable() {
        QMap<QString, ConsumptionRecord>& loginMap = DataManager::getInstance().getLoginCards();
        tableLogin->setRowCount(0);
        for (auto it = loginMap.begin(); it != loginMap.end(); ++it) {
            int row = tableLogin->rowCount();
            tableLogin->insertRow(row);
            tableLogin->setItem(row, 0, new QTableWidgetItem(it->cardId));
            tableLogin->setItem(row, 1, new QTableWidgetItem(it->rateStandardId));
            tableLogin->setItem(row, 2, new QTableWidgetItem(it->startTime.toString("yyyy-MM-dd HH:mm:ss")));
            tableLogin->setItem(row, 3, new QTableWidgetItem("上机中"));
        }
    }
    void refreshRecordTable(const QList<ConsumptionRecord>& records) {
        tableRecords->setRowCount(0);
        for (auto& cr : records) {
            int row = tableRecords->rowCount();
            tableRecords->insertRow(row);
            tableRecords->setItem(row, 0, new QTableWidgetItem(cr.cardId));
            tableRecords->setItem(row, 1, new QTableWidgetItem(cr.startTime.toString("yyyy-MM-dd HH:mm:ss")));
            tableRecords->setItem(row, 2, new QTableWidgetItem(cr.endTime.toString("yyyy-MM-dd HH:mm:ss")));
            tableRecords->setItem(row, 3, new QTableWidgetItem(QString::number(cr.consumeAmount, 'f', 2)));
            tableRecords->setItem(row, 4, new QTableWidgetItem(cr.rateStandardId));
        }
    }
private:
    // 卡管理控件
    QLineEdit *leAddCardId, *leAddCardName, *leAddCardBalance;
    QLineEdit *leCancelCardId;
    QLineEdit *leQueryCardId;
    QPushButton *btnAddCard, *btnCancelCard, *btnQueryCard;
    QLabel *lblCardResult;
    QTableWidget *tableCards;
    // 计费标准管理控件
    QLineEdit *leAddRateId, *leAddRateName, *leAddRateValue;
    QLineEdit *leModifyRateId, *leModifyRateValue;
    QPushButton *btnAddRate, *btnModifyRate;
    QTableWidget *tableRates;
    // 计费管理控件
    QLineEdit *leLoginCardId, *leLoginRateId;
    QLineEdit *leLogoutCardId;
    QPushButton *btnLogin, *btnLogout;
    QTableWidget *tableLogin;
    // 费用管理控件
    QLineEdit *leRechargeCardId, *leRechargeAmount;
    QLineEdit *leRefundCardId, *leRefundAmount;
    QPushButton *btnRecharge, *btnRefund;
    // 查询统计控件
    QLineEdit *leQueryRecordCardId;
    QPushButton *btnQueryRecord, *btnStatRevenue;
    QLabel *lblTotalRevenue;
    QTableWidget *tableRecords;
};

// 主函数
int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}

#include "main.moc"