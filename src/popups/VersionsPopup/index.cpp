#include "index.hpp"

#include <Geode/ui/MDPopup.hpp>
#include <Geode/ui/Scrollbar.hpp>

using namespace manager;

static constexpr float POPUP_WIDTH = 300.f;
static constexpr float POPUP_HEIGHT = 270.f;
static constexpr float PADDING = 12.f;
static constexpr float ROW_HEIGHT = 30.f;
static constexpr float NIGHTLY_ROW_HEIGHT = 36.f;
// Between the list's background and its rows
static constexpr float INSET = 5.f;
// Between the list and the rows pinned above and below it
static constexpr float PINNED_GAP = 6.f;
// Below the title
static constexpr float CONTENT_TOP = POPUP_HEIGHT - 40.f;
static constexpr float CONTENT_BOTTOM = 12.f;
static constexpr size_t MAX_COMMIT_LENGTH = 50;

VersionsPopup *VersionsPopup::create(std::string modID)
{
  auto ret = new VersionsPopup();

  if (ret->init(std::move(modID)))
  {
    ret->autorelease();
    return ret;
  }

  CC_SAFE_DELETE(ret);
  return nullptr;
}

VersionsPopup::~VersionsPopup()
{
  if (m_subscription)
    Manager::get().unsubscribe(*m_subscription);
}

bool VersionsPopup::init(std::string modID)
{
  auto state = Manager::get().find(modID);

  if (!state || !Popup::init(POPUP_WIDTH, POPUP_HEIGHT))
    return false;

  m_modID = std::move(modID);
  setTitle(state->entry.name);

  float width = m_size.width - PADDING * 2;

  // ! --- Pinned rows --- !
  // The recommended release above the list and the repo below it, always in view
  auto createSlot = [&](float centerY)
  {
    auto slot = CCNode::create();
    slot->setContentSize({width, ROW_HEIGHT});
    slot->setAnchorPoint({.5f, .5f});
    m_mainLayer->addChildAtPosition(slot, Anchor::Bottom, {0.f, centerY});
    return slot;
  };

  m_recommendedSlot = createSlot(CONTENT_TOP - ROW_HEIGHT / 2.f);
  m_repoSlot = createSlot(CONTENT_BOTTOM + ROW_HEIGHT / 2.f);

  // ! --- Versions list --- !
  float listTop = CONTENT_TOP - ROW_HEIGHT - PINNED_GAP;
  float listBottom = CONTENT_BOTTOM + ROW_HEIGHT + PINNED_GAP;
  auto listSize = CCSize{width, listTop - listBottom};
  float listY = (listTop + listBottom) / 2.f;

  auto listBG = NineSlice::create("square02b_001.png");
  listBG->setColor({0, 0, 0});
  listBG->setOpacity(75);
  listBG->setScale(.5f);
  listBG->setContentSize(listSize / listBG->getScale());
  m_mainLayer->addChildAtPosition(listBG, Anchor::Bottom, {0.f, listY});

  m_list = ScrollLayer::create({listSize.width - INSET * 2, listSize.height - INSET * 2});
  m_list->ignoreAnchorPointForPosition(false);
  m_list->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout(3.f));
  m_mainLayer->addChildAtPosition(m_list, Anchor::Bottom, {0.f, listY});

  // In the padding right of the list: shows there are more versions below
  auto scrollbar = Scrollbar::create(m_list);
  m_mainLayer->addChildAtPosition(scrollbar, Anchor::Bottom, {listSize.width / 2.f + PADDING / 2.f, listY});

  // Deferred: a click handler may trigger a rebuild that removes its own button
  m_subscription = Manager::get().subscribe([this]
                                            { scheduleOnce(schedule_selector(VersionsPopup::onRebuild), 0.f); });

  rebuildList();
  m_list->scrollToTop();

  Manager::get().fetchNightly(m_modID);

  return true;
}

void VersionsPopup::rebuildList()
{
  auto state = Manager::get().find(m_modID);
  auto content = m_list->m_contentLayer;

  if (!state)
    return;

  // Keep the scroll position across rebuilds
  float fromTop = content->getPositionY() + content->getContentHeight();
  float width = m_list->getContentWidth();
  float pinnedWidth = m_recommendedSlot->getContentWidth();

  // ! --- Pinned rows --- !
  auto recommended = state->recommended();

  m_recommendedSlot->removeAllChildren();
  m_recommendedSlot->addChildAtPosition(
      recommended ? createRow(*state, *recommended, pinnedWidth, true) : createNoRecommendedRow(*state, pinnedWidth),
      Anchor::Center);

  m_repoSlot->removeAllChildren();
  m_repoSlot->addChildAtPosition(createRepoRow(*state, pinnedWidth), Anchor::Center);

  // ! --- Versions list --- !
  content->removeAllChildren();
  content->addChild(createNightlyRow(*state, width));

  // The installed version isn't one of the releases (a local build): it still shows, as installed
  bool listed = !state->installed || std::ranges::any_of(state->releases, [&](auto const &release)
                                                         { return release.version == *state->installed; });
  if (!listed && !state->installedNightly)
    content->addChild(createInstalledRow(*state, width));

  for (auto const &release : state->releases)
  {
    if (&release != recommended)
      content->addChild(createRow(*state, release, width, false));
  }

  content->updateLayout();

  float minY = m_list->getContentHeight() - content->getContentHeight();
  content->setPositionY(std::clamp(fromTop - content->getContentHeight(), minY, 0.f));
}

void VersionsPopup::onRebuild(float)
{
  rebuildList();
}

CCNode *VersionsPopup::createRowBase(std::string const &id, float width, float height)
{
  auto row = CCNode::create();
  row->setContentSize({width, height});
  row->setAnchorPoint({.5f, .5f});
  row->setID(id);

  auto bg = NineSlice::create("square02b_001.png");
  bg->setColor({0, 0, 0});
  bg->setOpacity(60);
  bg->setScale(.35f);
  bg->setContentSize(row->getContentSize() / bg->getScale());
  row->addChildAtPosition(bg, Anchor::Center);

  return row;
}

static CCMenu *createActionMenu(CCNode *row, float width, float height)
{
  auto menu = CCMenu::create();
  menu->setContentSize({width * .3f, height});
  menu->setAnchorPoint({1.f, .5f});
  menu->setLayout(RowLayout::create()->setAxisAlignment(AxisAlignment::End)->setGap(4.f));
  row->addChildAtPosition(menu, Anchor::Right, {-6.f, 0.f});

  return menu;
}

// Where a row's title starts. The installed version gets a green dot in front of it
static float addInstalledDot(CCNode *row, bool installed, float y)
{
  static constexpr float LEFT = 8.f;
  static constexpr float RADIUS = 3.f;

  if (!installed)
    return LEFT;

  auto dot = CCDrawNode::create();
  dot->drawDot({0.f, 0.f}, RADIUS, {.47f, 1.f, .47f, 1.f});
  dot->setID("installed-dot");
  row->addChildAtPosition(dot, Anchor::Left, {LEFT + RADIUS, y});

  return LEFT + RADIUS * 2.f + 5.f;
}

// Cuts by characters, not bytes: a commit message isn't always ASCII
static std::string shorten(std::string const &text, size_t maxLength)
{
  size_t length = 0;

  for (size_t i = 0; i < text.size(); i++)
  {
    // Continuation bytes belong to the character before them
    if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80)
      continue;

    if (length++ == maxLength)
      return text.substr(0, i) + "...";
  }

  return text;
}

// ! --- Nightly --- !

CCNode *VersionsPopup::createNightlyRow(ModState const &state, float width)
{
  auto row = createRowBase("nightly", width, NIGHTLY_ROW_HEIGHT);

  auto const &nightly = state.nightly;
  bool installed = nightly && !state.nightlyLoading && state.installedNightly == nightly->sha;
  float left = addInstalledDot(row, installed, 7.f);

  auto title = CCLabelBMFont::create("Nightly", "goldFont.fnt");
  title->setScale(.55f);
  row->addChildAtPosition(title, Anchor::Left, {left, 7.f}, {0.f, .5f});

  auto hint = CCLabelBMFont::create("latest commit that passed CI", "chatFont.fnt");
  hint->setScale(.5f);
  hint->setColor({255, 200, 90});
  row->addChildAtPosition(hint, Anchor::Left, {left + title->getScaledContentWidth() + 6.f, 7.f}, {0.f, .5f});

  std::string details;

  if (state.nightlyLoading || !state.nightlyChecked)
    details = "Checking...";
  else if (!state.nightlyError.empty())
    details = state.nightlyError;
  else if (!nightly)
    details = "No successful builds yet";
  else
    details = fmt::format("{}  {}", nightly->shortSha(), shorten(nightly->message, MAX_COMMIT_LENGTH));

  auto detailsLabel = CCLabelBMFont::create(details.c_str(), "chatFont.fnt");
  detailsLabel->limitLabelWidth(width * .65f, .55f, .1f);
  detailsLabel->setOpacity(200);

  if (!state.nightlyError.empty() && !state.nightlyLoading)
    detailsLabel->setColor({255, 110, 110});

  row->addChildAtPosition(detailsLabel, Anchor::Left, {8.f, -8.f}, {0.f, .5f});

  if (!nightly || state.nightlyLoading || installed)
    return row;

  auto menu = createActionMenu(row, width, NIGHTLY_ROW_HEIGHT);

  auto spr = ButtonSprite::create(
      state.installedNightly ? "Update" : "Install", "goldFont.fnt", "GJ_button_01.png", .8f);
  spr->setScale(.5f);

  auto btn = CCMenuItemExt::createSpriteExtra(spr, [this](auto)
                                              {
    Manager::get().installNightly(m_modID);
    onClose(nullptr); });
  btn->setID("install-button");
  menu->addChild(btn);
  menu->updateLayout();

  return row;
}

// ! --- Releases --- !

CCNode *VersionsPopup::createRow(ModState const &state, github::Release const &release, float width, bool recommended)
{
  auto row = createRowBase(recommended ? "recommended" : release.tag, width, ROW_HEIGHT);

  // A nightly build has the version of a release but isn't it
  bool installed = state.installed && *state.installed == release.version && !state.installedNightly;
  bool incompatible = release.compat == github::Compat::No;
  float after = addInstalledDot(row, installed, 0.f);

  auto tag = CCLabelBMFont::create(release.tag.c_str(), "goldFont.fnt");
  tag->setScale(.55f);
  row->addChildAtPosition(tag, Anchor::Left, {after, 0.f}, {0.f, .5f});
  after += tag->getScaledContentWidth() + 6.f;

  auto addHint = [&](std::string const &text, ccColor3B color)
  {
    auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
    label->setScale(.55f);
    label->setColor(color);
    row->addChildAtPosition(label, Anchor::Left, {after, 0.f}, {0.f, .5f});
    after += label->getScaledContentWidth() + 6.f;
  };

  // The newest release that fits the running game
  if (recommended)
    addHint(fmt::format("recommended for GD {}", Loader::get()->getGameVersion()), {120, 255, 120});

  if (release.prerelease)
    addHint("pre-release", {255, 200, 90});

  // What it's built for instead
  if (incompatible)
    addHint(release.targetGD.empty() ? std::string("not compatible") : fmt::format("for GD {}", release.targetGD), {255, 110, 110});

  auto menu = createActionMenu(row, width, ROW_HEIGHT);

  // What changed in this release, before installing it
  if (!release.body.empty())
  {
    auto info = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    info->setScale(.55f);
    auto notes = CCMenuItemExt::createSpriteExtra(info, [tag = release.tag, body = release.body](auto)
                                                  { MDPopup::create(tag, body, "OK")->show(); });
    notes->setID("notes-button");
    menu->addChild(notes);
  }

  // Nothing to press on the installed version or on one that can't load here
  if (!installed && !incompatible)
  {
    bool older = state.installed && release.version < *state.installed;

    auto spr = ButtonSprite::create(
        older ? "Roll back" : "Install", "goldFont.fnt", older ? "GJ_button_02.png" : "GJ_button_01.png", .8f);
    spr->setScale(.5f);

    auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, tag = release.tag](auto)
                                                {
      Manager::get().install(m_modID, tag);
      onClose(nullptr); });
    btn->setID("install-button");
    menu->addChild(btn);
  }

  menu->updateLayout();

  return row;
}

// In the recommended slot when no release is known to fit
CCNode *VersionsPopup::createNoRecommendedRow(ModState const &state, float width)
{
  auto row = createRowBase("recommended", width, ROW_HEIGHT);

  auto text = state.releases.empty()
                  ? std::string("No releases yet")
                  : fmt::format("No release known to fit GD {} yet", Loader::get()->getGameVersion());

  auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
  label->limitLabelWidth(width - 16.f, .55f, .3f);
  label->setOpacity(150);
  row->addChildAtPosition(label, Anchor::Left, {8.f, 0.f}, {0.f, .5f});

  return row;
}

// ! --- A build that isn't a release --- !

CCNode *VersionsPopup::createInstalledRow(ModState const &state, float width)
{
  auto row = createRowBase("installed", width, ROW_HEIGHT);
  float left = addInstalledDot(row, true, 0.f);

  auto tag = CCLabelBMFont::create(state.installed->toVString().c_str(), "goldFont.fnt");
  tag->setScale(.55f);
  row->addChildAtPosition(tag, Anchor::Left, {left, 0.f}, {0.f, .5f});

  auto hint = CCLabelBMFont::create("not a release, built some other way", "chatFont.fnt");
  hint->setScale(.5f);
  hint->setOpacity(150);
  row->addChildAtPosition(hint, Anchor::Left, {left + tag->getScaledContentWidth() + 6.f, 0.f}, {0.f, .5f});

  return row;
}

// ! --- Repo --- !

CCNode *VersionsPopup::createRepoRow(ModState const &state, float width)
{
  auto row = createRowBase("repo", width, ROW_HEIGHT);

  auto label = CCLabelBMFont::create(fmt::format("github.com/{}", state.entry.repo).c_str(), "chatFont.fnt");
  label->limitLabelWidth(width * .6f, .55f, .3f);
  label->setOpacity(180);
  row->addChildAtPosition(label, Anchor::Left, {8.f, 0.f}, {0.f, .5f});

  auto menu = createActionMenu(row, width, ROW_HEIGHT);
  auto spr = ButtonSprite::create("Open", "goldFont.fnt", "GJ_button_04.png", .8f);
  spr->setScale(.5f);

  auto btn = CCMenuItemExt::createSpriteExtra(spr, [repo = state.entry.repo](auto)
                                              { web::openLinkInBrowser(fmt::format("https://github.com/{}", repo)); });
  btn->setID("repo-button");

  // Where to report a bug of the mod
  auto issuesSpr = ButtonSprite::create("Issues", "goldFont.fnt", "GJ_button_04.png", .8f);
  issuesSpr->setScale(.5f);
  auto issues = CCMenuItemExt::createSpriteExtra(issuesSpr, [repo = state.entry.repo](auto)
                                                 { web::openLinkInBrowser(fmt::format("https://github.com/{}/issues", repo)); });
  issues->setID("issues-button");
  menu->addChild(issues);
  menu->addChild(btn);
  menu->updateLayout();

  return row;
}
