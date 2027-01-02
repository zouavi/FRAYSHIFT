import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
PANEL=(ROOT/'Source/fps/Private/RixeLoadingScreenPanel.cpp').read_text(encoding='utf-8')
SUB=(ROOT/'Source/fps/Private/RixeLoadingScreenSubsystem.cpp').read_text(encoding='utf-8')


class LoadingReferenceVisual(unittest.TestCase):
    def test_map_titles_are_known_real_packages_and_no_url_echo(self):
        for map_name in ('Lvl_ArenaShooter','Lvl_RixeDepot','Lvl_RixeEstuaire','Lvl_RixeRange'):
            self.assertIn(f'Short==TEXT("{map_name}")',PANEL)
        self.assertIn('Map.LeftInline(Options)',PANEL)
        self.assertIn('return ERixeLoadingMap::Unknown',PANEL)
        self.assertNotIn('FText::FromString(Destination)',PANEL)
        self.assertIn('Context.OwningGameInstance!=GetGameInstance()',SUB)
        self.assertIn('PendingDestination.Reset()',SUB)

    def test_no_invented_mode_or_progress(self):
        self.assertIn('if (Parts.Num()<2) return FText::GetEmpty()',PANEL)
        self.assertIn('Map==ERixeLoadingMap::Arena',PANEL)
        self.assertIn('Mode.IsEmpty() ? EVisibility::Collapsed',PANEL)
        self.assertIn('SRixeLoadingRail',PANEL)
        self.assertIn('const float Width=(Size.X-4.f)*.20f',PANEL)
        self.assertNotIn('.Percent(',PANEL)
        self.assertIn('ForceVolatile(!bReducedMotion)',PANEL)
        self.assertIn('bReducedMotion && Size.X',PANEL)

    def test_explicit_rail_tints_and_indeterminate_layout(self):
        rail=PANEL.split('class SRixeLoadingRail',1)[1].split('TSharedRef<SWidget> RixeMakeLoadingView',1)[0]
        # Direct FSlateDrawElement::MakeBox defaults to white unless tint is passed.
        self.assertIn('White,ESlateDrawEffect::None,Tint',rail)
        self.assertIn('GetBrush("WhiteBrush")',rail)
        self.assertNotIn('FSlateRoundedBoxBrush',rail)
        self.assertIn('FLinearColor(.29f,.30f,.37f,.90f)',rail)
        self.assertIn('FLinearColor(.012f,.014f,.023f,.96f)',rail)
        self.assertIn('FLinearColor(1.f,.27f,.055f,1.f)',rail)
        self.assertIn('if (!bReducedMotion && Size.X>6.f && Size.Y>4.f)',rail)
        self.assertIn('HeightOverride(8.f)[SNew(SRixeLoadingRail)',PANEL)
        # ScaleToFit 1280x720. At 960x600 the nominal track/segment heights are
        # 6/3 px; at 1080p 12/6 px. Both retain a dark margin and fixed width.
        for sw,sh in ((960,600),(1920,1080)):
            scale=min(sw/1280,sh/720)
            self.assertGreaterEqual(8*scale,6)
            self.assertLessEqual(8*scale,12)
            self.assertGreaterEqual((8-4)*scale,3)
            for logical_width in (180,960):
                width=(logical_width-4)*.20
                self.assertLess(width,logical_width/4)
                for phase in (0.,.25,.5,.75,1.):
                    ping=1.-abs(phase*2.-1.)
                    x=2.+(logical_width-4.-width)*ping
                    self.assertGreaterEqual(x,2.)
                    self.assertLessEqual(x+width,logical_width-2.+1e-8)

    def test_ultra_and_readability_chrome(self):
        self.assertIn('SRixeLoadingChrome',PANEL)
        self.assertIn('Orient_Horizontal',PANEL)
        self.assertIn('Orient_Vertical',PANEL)
        self.assertIn('bUltra ? 82 : 68',PANEL)
        self.assertIn('Preset==ERixeGraphicsPreset::Ultra',SUB)
        self.assertIn('Value.Veil=IsUltraLoading() ? .12f : .28f',SUB)
        self.assertIn('ForceVolatile(Texture.IsBound() || Framing.IsBound())',PANEL)

    def test_approved_art_only_ultra_ready_and_no_travel_decode(self):
        select=SUB.split('UTexture2D* URixeLoadingScreenSubsystem::TravelTexture',1)[1].split('void URixeLoadingScreenSubsystem::CaptureDestination',1)[0]
        self.assertIn('if (Current) return Current.Get()',select)
        self.assertIn('SelectTravelTexture(Destination, IsUltraLoading())',select)
        self.assertLess(select.index('if (Current)'),select.index('if (bUltra)'))
        self.assertIn('MapArt.IsValidIndex(Index) && MapArt[Index]',select)
        self.assertIn('return OfficialArt.Get()',select)
        self.assertNotIn('ReadImage',select)
        self.assertNotIn('RixeReviewLoadingArt',SUB)
        self.assertNotIn('RixeArtReview',SUB)
        self.assertIn('FPaths::ProjectContentDir()/TEXT("Slate/Loading")',SUB)
        self.assertIn('if (!IsUltraLoading()) { CancelMapArt(); return; }',SUB)
        self.assertIn('Async(EAsyncExecution::ThreadPool,[Self,Root,Request]',SUB)
        self.assertIn('Request->Load() && Self.IsValid() && Self->IsUltraLoading()',SUB)
        self.assertIn('if (MapArtRequest) MapArtRequest->Store(false)',SUB)
        self.assertIn('OnSettingsApplied.AddUObject',SUB)
        self.assertIn('OnSettingsApplied.RemoveAll',SUB)
        self.assertIn('FSHA1::HashBuffer',SUB)
        self.assertIn('!ReadImage(Path,*Image,Error,Images[I].Bytes,Images[I].Sha1)',SUB)
        self.assertIn('Image->SizeX!=1600 || Image->SizeY!=900',SUB)
        self.assertIn('Slate/Loading', (ROOT/'Config/DefaultGame.ini').read_text(encoding='utf-8'))
        self.assertNotIn('Lvl_RixeEstuaire', (ROOT/'Config/DefaultGame.ini').read_text(encoding='utf-8'))

    def test_preview_and_both_travel_paths_use_same_view(self):
        self.assertIn('FString(), S->IsUltraLoading(), S->IsLoadingMotionReduced()',PANEL)
        self.assertIn('RixeMakeLoadingView(TravelTexture(PendingDestination)',SUB)
        self.assertIn('RixeMakeLoadingView(TravelTexture(SafeDestination)',SUB)
        self.assertIn('RixeLoadingMapForTravel(Destination,false,false)',SUB)
        self.assertIn('Match && Match->bReturnToLobby',SUB)
        self.assertIn('if (!bSeamless && (Map==ERixeLoadingMap::Arena || Map==ERixeLoadingMap::Depot))',PANEL)
        self.assertIn('PreLoadMapWithContext.AddUObject',SUB)
        self.assertIn('PreLoadMapWithContext.RemoveAll(this)',SUB)
        self.assertIn('Current ? Framing : DefaultFraming()',SUB)
        self.assertIn('Screen.bAutoCompleteWhenLoadingCompletes = true',SUB)


if __name__=='__main__':
    unittest.main()
