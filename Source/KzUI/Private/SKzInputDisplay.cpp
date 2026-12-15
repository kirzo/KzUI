// Copyright 2026 kirzo

#include "SKzInputDisplay.h"
#include "KzUIInputSettings.h"
#include "KzUIInputSubsystem.h"

#include "Algo/AnyOf.h"
#include "Algo/Reverse.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GeomTools.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"

/** Watches every input Slate receives without consuming any, for the display to pick its player's. */
class FKzInputDisplayProcessor : public IInputProcessor
{
public:
	explicit FKzInputDisplayProcessor(const TSharedRef<SKzInputDisplay>& InDisplay) : Display(InDisplay) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (!InKeyEvent.IsRepeat())
		{
			Key(InKeyEvent, InKeyEvent.GetKey(), true);
		}
		return false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Key(InKeyEvent, InKeyEvent.GetKey(), false);
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		if (const TSharedPtr<SKzInputDisplay> Pinned = Display.Pin())
		{
			Pinned->HandleAxis(InAnalogInputEvent.GetUserIndex(), InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetAnalogValue());
		}
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Key(MouseEvent, MouseEvent.GetEffectingButton(), true);
		return false;
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Key(MouseEvent, MouseEvent.GetEffectingButton(), false);
		return false;
	}

	/** The second press of a double click comes as this instead of a button down. */
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		return HandleMouseButtonDownEvent(SlateApp, MouseEvent);
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		const TSharedPtr<SKzInputDisplay> Pinned = Display.Pin();
		if (Pinned && InWheelEvent.GetWheelDelta() != 0.f)
		{
			Pinned->HandleWheel(InWheelEvent.GetUserIndex(), InWheelEvent.GetWheelDelta());
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("KzInputDisplay"); }

private:
	void Key(const FInputEvent& Event, const FKey& InKey, bool bDown)
	{
		if (const TSharedPtr<SKzInputDisplay> Pinned = Display.Pin())
		{
			Pinned->HandleKey(Event.GetUserIndex(), InKey, bDown);
		}
	}

	TWeakPtr<SKzInputDisplay> Display;
};

namespace
{
	// The pad is drawn in design units: the outline of a reference pad, narrowed and with its legs cut short
	constexpr float CX = 130.825f;
	constexpr float AY = 120.689f;
	constexpr float WidthScale = 0.85f;
	constexpr float LegScale = 0.4f;
	constexpr float ButtonScale = 1.25f;
	constexpr float BumperLine = 14.f;
	constexpr float LowRow = 92.5f;

	constexpr float PadX(float X) { return CX + (X - CX) * WidthScale; }

	constexpr float BoxX0 = CX - (CX + 4.f) * WidthScale;
	constexpr float BoxW = (2.f * CX + 8.f) * WidthScale;
	constexpr float BoxY0 = -21.f;
	constexpr float BoxH = AY + (168.75f - AY) * LegScale + 3.f - BoxY0;
	constexpr float PillBand = 16.f;
	constexpr float TapeGap = 6.f;
	constexpr float TapeH = 40.f;

	constexpr double ChordWindow = 0.05;
	constexpr double HistoryWindow = 3.0;
	constexpr int32 MaxEntries = 32;

	enum : int32 { LayerBack, LayerPart, LayerOver, LayerThumb, LayerInk, LayerCount };

	const FLinearColor BodyColor(FColor(0x44, 0x44, 0x41));
	const FLinearColor ButtonColor(FColor(0x5F, 0x5E, 0x5A));
	const FLinearColor DarkColor(FColor(0x2C, 0x2C, 0x2A));
	const FLinearColor TextColor(FColor(0xD3, 0xD1, 0xC7));
	const FLinearColor OnColor(FColor(0xEF, 0x9F, 0x27));
	const FLinearColor OnTextColor(FColor(0x41, 0x24, 0x02));

	FLinearColor PartColor(bool bOn) { return bOn ? OnColor : ButtonColor; }
	FLinearColor InkColor(bool bOn) { return bOn ? OnTextColor : TextColor; }

	/** Shapes drawn as lines, since no font is sure to have them. */
	enum class EGlyph : uint8 { None, Triangle, Square, Circle, Cross, Arrow, SolidArrow, Minus, Plus };

	/** A piece of a label: text, or a glyph. */
	struct FToken
	{
		FString Text;
		EGlyph Glyph = EGlyph::None;
		/** Octant of an arrow, counterclockwise from the right. */
		int32 Dir = 0;
	};

	FToken WordToken(const FString& Text) { return FToken{ Text }; }
	FToken GlyphToken(EGlyph Glyph, int32 Dir = 0) { return FToken{ FString(), Glyph, Dir }; }

	FSlateFontInfo MakeFont(float Size)
	{
		// Slate sizes are points: 0.75 turns design units into them
		return FCoreStyle::GetDefaultFontStyle("Bold", Size * 0.75f);
	}

	FVector2f MeasureText(const FString& Text, float Size)
	{
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, MakeFont(Size));
	}

	struct FPadShape
	{
		TArray<FVector2f> Outline;
		TArray<FVector2f> Body;
		TArray<FVector2f> LobeOutlines[2];
		TArray<FVector2f> Lobes[2];
		float SeparatorX[2] = { 0.f, 0.f };
	};

	TArray<FVector2f> ToFloat(const TArray<FVector2D>& Points, bool bClose)
	{
		TArray<FVector2f> Out;
		for (const FVector2D& Point : Points)
		{
			Out.Add(FVector2f(Point));
		}
		if (bClose && !Points.IsEmpty())
		{
			Out.Add(FVector2f(Points[0]));
		}
		return Out;
	}

	TArray<FVector2f> Triangulate(TArray<FVector2D> Polygon)
	{
		if (!FGeomTools2D::IsPolygonWindingCCW(Polygon))
		{
			Algo::Reverse(Polygon);
		}
		TArray<FVector2D> Triangles;
		FGeomTools2D::TriangulatePoly(Triangles, Polygon, false);
		return ToFloat(Triangles, false);
	}

	/** The part of the polygon where Distance is not positive. */
	TArray<FVector2D> ClipPolygon(const TArray<FVector2D>& Polygon, TFunctionRef<double(const FVector2D&)> Distance)
	{
		TArray<FVector2D> Out;
		for (int32 Index = 0; Index < Polygon.Num(); ++Index)
		{
			const FVector2D& A = Polygon[Index];
			const FVector2D& B = Polygon[(Index + 1) % Polygon.Num()];
			const double DistanceA = Distance(A);
			const double DistanceB = Distance(B);
			if (DistanceA <= 0.0)
			{
				Out.Add(A);
			}
			if ((DistanceA <= 0.0) != (DistanceB <= 0.0))
			{
				Out.Add(A + (B - A) * (DistanceA / (DistanceA - DistanceB)));
			}
		}
		return Out;
	}

	FPadShape BuildPadShape()
	{
		struct FSegment { FVector2D C1, C2, End; bool bCurve; };
		const FVector2D Start(62.174, 0.0);
		const FSegment Path[] =
		{
			{ { 19.516, 0.0 }, { -32.473, 168.75 }, { 26.399, 168.75 }, true },
			{ { 48.458, 168.75 }, { 69.467, 132.919 }, { 80.604, 120.689 }, true },
			{ {}, {}, { 181.044, 120.689 }, false },
			{ { 192.181, 132.919 }, { 213.188, 168.75 }, { 235.247, 168.75 }, true },
			{ { 294.118, 168.75 }, { 242.130, 0.0 }, { 199.472, 0.0 }, true },
			{ {}, {}, { 168.034, 0.0 }, false },
			{ { 161.974, 0.0 }, { 153.830, 10.842 }, { 148.522, 10.842 }, true },
			{ {}, {}, { 113.124, 10.842 }, false },
			{ { 107.817, 10.842 }, { 99.671, 0.0 }, { 93.610, 0.0 }, true },
		};

		// Control points are squeezed too, so the curves keep their character
		const auto Squeeze = [](const FVector2D& P)
		{
			return FVector2D(PadX(P.X), P.Y > AY ? AY + (P.Y - AY) * LegScale : P.Y);
		};

		TArray<FVector2D> Outline = { Squeeze(Start) };
		FVector2D From = Start;
		for (const FSegment& Segment : Path)
		{
			if (Segment.bCurve)
			{
				const FVector2D P0 = Squeeze(From), P1 = Squeeze(Segment.C1), P2 = Squeeze(Segment.C2), P3 = Squeeze(Segment.End);
				constexpr int32 Steps = 16;
				for (int32 Step = 1; Step <= Steps; ++Step)
				{
					const double T = double(Step) / Steps;
					const double U = 1.0 - T;
					Outline.Add(P0 * (U * U * U) + P1 * (3.0 * U * U * T) + P2 * (3.0 * U * T * T) + P3 * (T * T * T));
				}
			}
			else
			{
				Outline.Add(Squeeze(Segment.End));
			}
			From = Segment.End;
		}

		FPadShape Shape;
		Shape.Body = Triangulate(Outline);
		Shape.Outline = ToFloat(Outline, true);

		// The bumpers are the body above their line, on each side of the notch
		const TArray<FVector2D> Top = ClipPolygon(Outline, [](const FVector2D& P) { return P.Y - BumperLine; });
		Shape.SeparatorX[0] = TNumericLimits<float>::Max();
		Shape.SeparatorX[1] = TNumericLimits<float>::Lowest();
		for (const FVector2D& Point : Top)
		{
			if (FMath::IsNearlyEqual(Point.Y, double(BumperLine), 1e-3))
			{
				Shape.SeparatorX[0] = FMath::Min(Shape.SeparatorX[0], float(Point.X));
				Shape.SeparatorX[1] = FMath::Max(Shape.SeparatorX[1], float(Point.X));
			}
		}

		const double NotchX[2] = { PadX(113.124f), PadX(148.522f) };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const TArray<FVector2D> Lobe = ClipPolygon(Top, [&NotchX, Side](const FVector2D& P) { return Side ? NotchX[1] - P.X : P.X - NotchX[0]; });
			Shape.Lobes[Side] = Triangulate(Lobe);
			Shape.LobeOutlines[Side] = ToFloat(Lobe, true);
		}
		return Shape;
	}

	const FPadShape& GetPadShape()
	{
		static const FPadShape Shape = BuildPadShape();
		return Shape;
	}

	/** A closed convex outline drawn Thickness wide and round on the outside, like a stroke with round joins: its triangles and both its edges. */
	struct FStroke
	{
		TArray<FVector2f> Triangles;
		TArray<FVector2f> Outer;
		TArray<FVector2f> Inner;
	};

	FStroke StrokeConvex(TArray<FVector2f> Points, float Thickness)
	{
		FStroke Stroke;

		// Points that meet would leave an edge without a direction
		for (int32 Index = Points.Num() - 1; Index > 0; --Index)
		{
			if (Points[Index].Equals(Points[Index - 1], 1e-4f))
			{
				Points.RemoveAt(Index);
			}
		}
		if (Points.Num() > 1 && Points.Last().Equals(Points[0], 1e-4f))
		{
			Points.Pop();
		}
		const int32 Num = Points.Num();
		if (Num < 3)
		{
			return Stroke;
		}

		FVector2f Centroid = FVector2f::ZeroVector;
		for (const FVector2f& Point : Points)
		{
			Centroid += Point / float(Num);
		}

		// Outward, for the edge from each point to the next
		TArray<FVector2f> Normals;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const FVector2f& A = Points[Index];
			const FVector2f& B = Points[(Index + 1) % Num];
			FVector2f Normal = FVector2f(B.Y - A.Y, A.X - B.X).GetSafeNormal();
			if (FVector2f::DotProduct(Normal, (A + B) / 2.f - Centroid) < 0.f)
			{
				Normal = -Normal;
			}
			Normals.Add(Normal);
		}

		// Sharp inside, an arc around each point outside
		const float Half = Thickness / 2.f;
		TArray<int32> ArcStarts;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const FVector2f& In = Normals[(Index + Num - 1) % Num];
			const FVector2f& Out = Normals[Index];
			Stroke.Inner.Add(Points[Index] - (In + Out) * Half / (1.f + FVector2f::DotProduct(In, Out)));

			const float From = FMath::Atan2(In.Y, In.X);
			const float Turn = FMath::FindDeltaAngleRadians(From, FMath::Atan2(Out.Y, Out.X));
			const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FMath::Abs(Turn) / FMath::DegreesToRadians(15.f)));
			ArcStarts.Add(Stroke.Outer.Num());
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const float Angle = From + Turn * Step / Steps;
				Stroke.Outer.Add(Points[Index] + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Half);
			}
		}

		for (int32 Index = 0; Index < Num; ++Index)
		{
			const int32 Next = (Index + 1) % Num;
			const int32 Last = (Next == 0 ? Stroke.Outer.Num() : ArcStarts[Next]) - 1;
			for (int32 Arc = ArcStarts[Index]; Arc < Last; ++Arc)
			{
				Stroke.Triangles.Append({ Stroke.Inner[Index], Stroke.Outer[Arc], Stroke.Outer[Arc + 1] });
			}
			const FVector2f NextStart = Stroke.Outer[ArcStarts[Next]];
			Stroke.Triangles.Append({ Stroke.Inner[Index], Stroke.Outer[Last], NextStart });
			Stroke.Triangles.Append({ Stroke.Inner[Index], NextStart, Stroke.Inner[Next] });
		}

		const FVector2f OuterStart = Stroke.Outer[0];
		const FVector2f InnerStart = Stroke.Inner[0];
		Stroke.Outer.Add(OuterStart);
		Stroke.Inner.Add(InnerStart);
		return Stroke;
	}

	/** A square with round corners, as an outline; a radius of half its size makes a circle. */
	TArray<FVector2f> RoundedSquare(const FVector2f& Center, float HalfSize, float Radius)
	{
		const float Inset = HalfSize - Radius;
		const FVector2f Corners[4] = { { Inset, Inset }, { -Inset, Inset }, { -Inset, -Inset }, { Inset, -Inset } };
		TArray<FVector2f> Points;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			for (int32 Step = 0; Step <= 8; ++Step)
			{
				const float Angle = UE_HALF_PI * (Corner + Step / 8.f);
				Points.Add(Center + Corners[Corner] + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
		}
		return Points;
	}

	/** Four arms out from the middle, Thickness wide with round ends, as one outline: a cross or a plus. */
	TArray<FVector2D> Arms(const FVector2f& Center, float FirstDegrees, float Length, float Thickness)
	{
		const float Half = Thickness / 2.f;
		TArray<FVector2D> Outline;
		for (int32 Arm = 0; Arm < 4; ++Arm)
		{
			const float Angle = FMath::DegreesToRadians(FirstDegrees + 90.f * Arm);
			const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
			const FVector2f NextDirection(-Direction.Y, Direction.X);
			for (int32 Step = 0; Step <= 8; ++Step)
			{
				const float CapAngle = Angle - UE_HALF_PI + UE_PI * Step / 8.f;
				Outline.Add(FVector2D(Center + Direction * Length + FVector2f(FMath::Cos(CapAngle), FMath::Sin(CapAngle)) * Half));
			}
			Outline.Add(FVector2D(Center + (Direction + NextDirection) * Half));
		}
		return Outline;
	}

	/** A key of the keyboard view: position and width in keys, from the top left of a US layout. */
	struct FKeyCap
	{
		FKey Key;
		float X = 0.f;
		float Y = 0.f;
		float W = 1.f;
		const TCHAR* Label = nullptr;
	};

	const TArray<FKeyCap>& GetKeyboardLayout()
	{
		static const TArray<FKeyCap> Layout = []
		{
			TArray<FKeyCap> Caps;
			const auto Row = [&Caps](float Y, float X, std::initializer_list<FKey> Keys)
			{
				for (const FKey& Key : Keys)
				{
					Caps.Add({ Key, X, Y });
					X += 1.f;
				}
			};

			Caps.Add({ EKeys::Escape, 0.f, 0.f, 1.f, TEXT("Esc") });
			Row(0.f, 2.f, { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4 });
			Row(0.f, 6.5f, { EKeys::F5, EKeys::F6, EKeys::F7, EKeys::F8 });
			Row(0.f, 11.f, { EKeys::F9, EKeys::F10, EKeys::F11, EKeys::F12 });
			Caps.Add({ EKeys::ScrollLock, 16.25f, 0.f, 1.f, TEXT("ScrLk") });
			Caps.Add({ EKeys::Pause, 17.25f, 0.f, 1.f, TEXT("Pause") });

			Row(1.5f, 0.f, { EKeys::Tilde, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::Hyphen, EKeys::Equals });
			Caps.Add({ EKeys::BackSpace, 13.f, 1.5f, 2.f, TEXT("Bksp") });
			Caps.Add({ EKeys::Tab, 0.f, 2.5f, 1.5f, TEXT("Tab") });
			Row(2.5f, 1.5f, { EKeys::Q, EKeys::W, EKeys::E, EKeys::R, EKeys::T, EKeys::Y, EKeys::U, EKeys::I, EKeys::O, EKeys::P, EKeys::LeftBracket, EKeys::RightBracket });
			Caps.Add({ EKeys::Backslash, 13.5f, 2.5f, 1.5f });
			Caps.Add({ EKeys::CapsLock, 0.f, 3.5f, 1.75f, TEXT("Caps") });
			Row(3.5f, 1.75f, { EKeys::A, EKeys::S, EKeys::D, EKeys::F, EKeys::G, EKeys::H, EKeys::J, EKeys::K, EKeys::L, EKeys::Semicolon, EKeys::Apostrophe });
			Caps.Add({ EKeys::Enter, 12.75f, 3.5f, 2.25f, TEXT("Enter") });
			Caps.Add({ EKeys::LeftShift, 0.f, 4.5f, 2.25f, TEXT("Shift") });
			Row(4.5f, 2.25f, { EKeys::Z, EKeys::X, EKeys::C, EKeys::V, EKeys::B, EKeys::N, EKeys::M, EKeys::Comma, EKeys::Period, EKeys::Slash });
			Caps.Add({ EKeys::RightShift, 12.25f, 4.5f, 2.75f, TEXT("Shift") });
			Caps.Add({ EKeys::LeftControl, 0.f, 5.5f, 1.25f, TEXT("Ctrl") });
			Caps.Add({ EKeys::LeftCommand, 1.25f, 5.5f, 1.25f, TEXT("Win") });
			Caps.Add({ EKeys::LeftAlt, 2.5f, 5.5f, 1.25f, TEXT("Alt") });
			Caps.Add({ EKeys::SpaceBar, 3.75f, 5.5f, 6.25f, TEXT("Space") });
			Caps.Add({ EKeys::RightAlt, 10.f, 5.5f, 1.25f, TEXT("Alt") });
			Caps.Add({ EKeys::RightCommand, 11.25f, 5.5f, 1.25f, TEXT("Win") });
			Caps.Add({ EKeys::RightControl, 13.75f, 5.5f, 1.25f, TEXT("Ctrl") });

			Caps.Add({ EKeys::Insert, 15.25f, 1.5f, 1.f, TEXT("Ins") });
			Caps.Add({ EKeys::Home, 16.25f, 1.5f, 1.f, TEXT("Home") });
			Caps.Add({ EKeys::PageUp, 17.25f, 1.5f, 1.f, TEXT("PgUp") });
			Caps.Add({ EKeys::Delete, 15.25f, 2.5f, 1.f, TEXT("Del") });
			Caps.Add({ EKeys::End, 16.25f, 2.5f, 1.f, TEXT("End") });
			Caps.Add({ EKeys::PageDown, 17.25f, 2.5f, 1.f, TEXT("PgDn") });
			Caps.Add({ EKeys::Up, 16.25f, 4.5f });
			Row(5.5f, 15.25f, { EKeys::Left, EKeys::Down, EKeys::Right });
			return Caps;
		}();
		return Layout;
	}

	bool IsPlayStation(EKzUIInputDevice Device)
	{
		return Device == EKzUIInputDevice::DualShock || Device == EKzUIInputDevice::DualSense;
	}

	/** Face buttons by position: top, left, right, bottom. */
	const FKey& GetFaceKey(int32 Face)
	{
		static const FKey Keys[] = { EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Bottom };
		return Keys[Face];
	}

	/** Same order as the face buttons, for the d-pad arms too. */
	const FVector2f FaceDirs[] = { FVector2f(0.f, -1.f), FVector2f(-1.f, 0.f), FVector2f(1.f, 0.f), FVector2f(0.f, 1.f) };

	int32 GetArrowDir(const FKey& Key)
	{
		if (Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Right) return 0;
		if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Up) return 2;
		if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Left) return 4;
		if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Down) return 6;
		return INDEX_NONE;
	}

	bool IsStickDirection(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right
			|| Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down || Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
	}

	/** The key's label as the device prints it. */
	void AddKeyTokens(TArray<FToken>& Out, const FKey& Key, EKzUIInputDevice Device)
	{
		const bool bPlayStation = IsPlayStation(Device);
		const bool bSwitch = Device == EKzUIInputDevice::Switch;
		const auto Pick = [&](const TCHAR* Xbox, const TCHAR* PlayStation, const TCHAR* Switch)
		{
			Out.Add(WordToken(bPlayStation ? PlayStation : bSwitch ? Switch : Xbox));
		};

		for (int32 Face = 0; Face < 4; ++Face)
		{
			if (Key == GetFaceKey(Face))
			{
				static const TCHAR* XboxFaces[] = { TEXT("Y"), TEXT("X"), TEXT("B"), TEXT("A") };
				static const TCHAR* SwitchFaces[] = { TEXT("X"), TEXT("Y"), TEXT("A"), TEXT("B") };
				static const EGlyph PlayStationFaces[] = { EGlyph::Triangle, EGlyph::Square, EGlyph::Circle, EGlyph::Cross };
				Out.Add(bPlayStation ? GlyphToken(PlayStationFaces[Face]) : WordToken(bSwitch ? SwitchFaces[Face] : XboxFaces[Face]));
				return;
			}
		}

		if (const int32 Dir = GetArrowDir(Key); Dir != INDEX_NONE)
		{
			if (Key.IsGamepadKey())
			{
				Out.Add(WordToken(TEXT("D")));
			}
			Out.Add(GlyphToken(EGlyph::Arrow, Dir));
		}
		else if (Key == EKeys::Gamepad_LeftShoulder) Pick(TEXT("LB"), TEXT("L1"), TEXT("L"));
		else if (Key == EKeys::Gamepad_RightShoulder) Pick(TEXT("RB"), TEXT("R1"), TEXT("R"));
		else if (Key == EKeys::Gamepad_LeftTrigger) Pick(TEXT("LT"), TEXT("L2"), TEXT("ZL"));
		else if (Key == EKeys::Gamepad_RightTrigger) Pick(TEXT("RT"), TEXT("R2"), TEXT("ZR"));
		else if (Key == EKeys::Gamepad_LeftThumbstick) Pick(TEXT("LS"), TEXT("L3"), TEXT("LS"));
		else if (Key == EKeys::Gamepad_RightThumbstick) Pick(TEXT("RS"), TEXT("R3"), TEXT("RS"));
		else if (Key == EKeys::Gamepad_Special_Left) Pick(TEXT("View"), Device == EKzUIInputDevice::DualSense ? TEXT("Create") : TEXT("Share"), TEXT("-"));
		else if (Key == EKeys::Gamepad_Special_Right) Pick(TEXT("Menu"), TEXT("Options"), TEXT("+"));
		else if (Key == EKeys::LeftMouseButton) Out.Add(WordToken(TEXT("LMB")));
		else if (Key == EKeys::RightMouseButton) Out.Add(WordToken(TEXT("RMB")));
		else if (Key == EKeys::MiddleMouseButton) Out.Add(WordToken(TEXT("MMB")));
		else if (Key == EKeys::ThumbMouseButton) Out.Add(WordToken(TEXT("M4")));
		else if (Key == EKeys::ThumbMouseButton2) Out.Add(WordToken(TEXT("M5")));
		else if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown)
		{
			Out.Add(WordToken(TEXT("Wheel")));
			Out.Add(GlyphToken(EGlyph::Arrow, Key == EKeys::MouseScrollUp ? 2 : 6));
		}
		else
		{
			const FKeyCap* Cap = GetKeyboardLayout().FindByPredicate([&Key](const FKeyCap& Each) { return Each.Key == Key; });
			Out.Add(WordToken(Cap && Cap->Label ? FString(Cap->Label) : Key.GetDisplayName(false).ToString()));
		}
	}
}

/** Draws in design units placed on the widget by Origin and Scale, with the display's opacity. */
struct FKzInputDisplayPainter
{
	FKzInputDisplayPainter(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayerId, const FVector2f& InOrigin, float InScale, float InOpacity)
		: Geometry(InGeometry), Elements(InElements), LayerId(InLayerId), Origin(InOrigin), Scale(InScale), Opacity(InOpacity)
	{
	}

	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	int32 LayerId;
	FVector2f Origin;
	float Scale;
	float Opacity;
	/** Extra fade for what is drawn next. */
	float Alpha = 1.f;

	FPaintGeometry Paint(const FVector2f& TopLeft, const FVector2f& Size) const
	{
		return Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Scale, Origin + TopLeft * Scale));
	}

	FLinearColor Tint(const FLinearColor& Color) const
	{
		return Color.CopyWithNewOpacity(Color.A * Opacity * Alpha);
	}

	/** One screen pixel, in design units. */
	float Pixel() const
	{
		return 1.f / (Scale * Geometry.Scale);
	}

	/** Corners are top left, top right, bottom right, bottom left. */
	void Box(int32 Layer, const FVector2f& Center, const FVector2f& Size, const FVector4f& Radii, const FLinearColor& Color) const
	{
		const FSlateRoundedBoxBrush Brush(FLinearColor::White, FVector4(Radii.X, Radii.Y, Radii.Z, Radii.W));
		FSlateDrawElement::MakeBox(Elements, LayerId + Layer, Paint(Center - Size / 2.f, Size), &Brush, ESlateDrawEffect::None, Tint(Color));
	}

	void Box(int32 Layer, const FVector2f& Center, const FVector2f& Size, float Radius, const FLinearColor& Color) const
	{
		Box(Layer, Center, Size, FVector4f(Radius, Radius, Radius, Radius), Color);
	}

	void Circle(int32 Layer, const FVector2f& Center, float Radius, const FLinearColor& Color) const
	{
		Box(Layer, Center, FVector2f(Radius * 2.f), Radius, Color);
	}

	void Lines(int32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness) const
	{
		FSlateDrawElement::MakeLines(Elements, LayerId + Layer, Geometry.ToPaintGeometry(FSlateLayoutTransform(Scale, Origin)), MoveTemp(Points), ESlateDrawEffect::None, Tint(Color), true, Thickness * Scale * Geometry.Scale);
	}

	/** Triangles as a flat list, three points each. Not antialiased: outline them. */
	void Fill(int32 Layer, const TArray<FVector2f>& Triangles, const FLinearColor& Color) const
	{
		const FSlateRenderTransform& Render = Geometry.GetAccumulatedRenderTransform();
		const FColor VertexColor = Tint(Color).ToFColorSRGB();
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		for (const FVector2f& Point : Triangles)
		{
			Indices.Add(static_cast<SlateIndex>(Vertices.Num()));
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(FSlateRenderTransform(), Render.TransformPoint(Origin + Point * Scale), FVector2f::ZeroVector, VertexColor));
		}
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FAppStyle::GetBrush("WhiteBrush"));
		FSlateDrawElement::MakeCustomVerts(Elements, LayerId + Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}

	/** A filled polygon, its edge antialiased. */
	void Polygon(int32 Layer, const TArray<FVector2D>& Points, const FLinearColor& Color) const
	{
		Fill(Layer, Triangulate(Points), Color);
		Lines(Layer, ToFloat(Points, true), Color, Pixel());
	}

	/** A closed convex outline drawn Thickness wide, round on the outside. */
	void Stroke(int32 Layer, const TArray<FVector2f>& Points, float Thickness, const FLinearColor& Color) const
	{
		FStroke Shape = StrokeConvex(Points, Thickness);
		Fill(Layer, Shape.Triangles, Color);
		Lines(Layer, MoveTemp(Shape.Outer), Color, Pixel());
		Lines(Layer, MoveTemp(Shape.Inner), Color, Pixel());
	}

	void Text(int32 Layer, const FString& String, const FVector2f& Center, float Size, const FLinearColor& Color) const
	{
		const FVector2f Extent = MeasureText(String, Size);
		FSlateDrawElement::MakeText(Elements, LayerId + Layer, Paint(Center - Extent / 2.f, Extent), String, MakeFont(Size), ESlateDrawEffect::None, Tint(Color));
	}

	void Glyph(int32 Layer, EGlyph Kind, int32 Dir, const FVector2f& C, float Size, const FLinearColor& Color) const
	{
		const float H = Size * 0.4f;
		const float Thickness = FMath::Max(1.2f, Size * 0.13f);
		switch (Kind)
		{
		case EGlyph::Triangle:
			Stroke(Layer, { C + FVector2f(0.f, -H * 1.125f), C + FVector2f(H, H * 0.75f), C + FVector2f(-H, H * 0.75f) }, Thickness, Color);
			break;
		case EGlyph::Square:
			Stroke(Layer, RoundedSquare(C, H * 0.875f, H * 0.3125f), Thickness, Color);
			break;
		case EGlyph::Circle:
			Stroke(Layer, RoundedSquare(C, H, H), Thickness, Color);
			break;
		case EGlyph::Cross:
			Polygon(Layer, Arms(C, 45.f, H * 1.237f, Thickness), Color);
			break;
		case EGlyph::Arrow:
		case EGlyph::SolidArrow:
		{
			const float Angle = Dir * UE_HALF_PI / 2.f;
			const FVector2f Forward(FMath::Cos(Angle), -FMath::Sin(Angle));
			const FVector2f Side(-Forward.Y, Forward.X);
			const auto At = [&C, &Forward, &Side, H](float Along, float Across) { return FVector2D(C + (Forward * Along + Side * Across) * H); };
			if (Kind == EGlyph::Arrow)
			{
				Polygon(Layer, { At(1.1f, 0.f), At(-1.1f, 1.3f), At(-1.1f, -1.3f) }, Color);
			}
			else
			{
				// Head and shaft as one shape
				Polygon(Layer, { At(1.2f, 0.f), At(0.15f, 1.05f), At(0.15f, 0.375f), At(-1.2f, 0.375f), At(-1.2f, -0.375f), At(0.15f, -0.375f), At(0.15f, -1.05f) }, Color);
			}
			break;
		}
		case EGlyph::Plus:
			Polygon(Layer, Arms(C, 0.f, H, Thickness), Color);
			break;
		case EGlyph::Minus:
			Box(Layer, C, FVector2f(H * 2.f + Thickness, Thickness), Thickness / 2.f, Color);
			break;
		default:
			break;
		}
	}

	static float TokenWidth(const FToken& Token, float Size)
	{
		return Token.Glyph == EGlyph::None ? MeasureText(Token.Text, Size).X : Size * 0.95f;
	}

	static float TokensWidth(const TArray<FToken>& Tokens, float Size)
	{
		float Width = 0.f;
		for (const FToken& Token : Tokens)
		{
			Width += TokenWidth(Token, Size);
		}
		return Width;
	}

	void Tokens(int32 Layer, const TArray<FToken>& Items, const FVector2f& Center, float Size, const FLinearColor& Color) const
	{
		float Left = Center.X - TokensWidth(Items, Size) / 2.f;
		for (const FToken& Token : Items)
		{
			const float Width = TokenWidth(Token, Size);
			const FVector2f TokenCenter(Left + Width / 2.f, Center.Y);
			if (Token.Glyph == EGlyph::None)
			{
				Text(Layer, Token.Text, TokenCenter, Size, Color);
			}
			else
			{
				Glyph(Layer, Token.Glyph, Token.Dir, TokenCenter, Size, Color);
			}
			Left += Width;
		}
	}

	void PushClip(const FVector2f& TopLeft, const FVector2f& Size) const
	{
		Elements.PushClip(FSlateClippingZone(Paint(TopLeft, Size)));
	}

	void PopClip() const
	{
		Elements.PopClip();
	}
};

void SKzInputDisplay::Construct(const FArguments& InArgs, UKzUIInputSubsystem* InSubsystem)
{
	Subsystem = InSubsystem;
	SetVisibility(EVisibility::HitTestInvisible);
	// Live input: painted every frame, never cached
	ForceVolatile(true);
	RefreshBoundKeys();

	// First in line, so a preprocessor that consumes an input cannot hide it
	Processor = MakeShared<FKzInputDisplayProcessor>(SharedThis(this));
	FSlateApplication::Get().RegisterInputPreProcessor(Processor, 0);
}

SKzInputDisplay::~SKzInputDisplay()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
	}
}

void SKzInputDisplay::RefreshBoundKeys()
{
	BoundKeys.Reset();
	const UKzUIInputSubsystem* Owner = Subsystem.Get();
	const ULocalPlayer* LocalPlayer = Owner ? Owner->GetLocalPlayer<ULocalPlayer>() : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (const UEnhancedPlayerInput* PlayerInput = EnhancedInput ? EnhancedInput->GetPlayerInput() : nullptr)
	{
		for (const FEnhancedActionKeyMapping& Mapping : PlayerInput->GetEnhancedActionMappingsView())
		{
			BoundKeys.Add(Mapping.Key);
		}
	}
}

void SKzInputDisplay::ClearInput()
{
	Held.Empty();
	Axes.Empty();
	StickDir = INDEX_NONE;
	ActiveStickId = INDEX_NONE;
}

bool SKzInputDisplay::IsOwnUser(uint32 UserIndex) const
{
	const UKzUIInputSubsystem* Owner = Subsystem.Get();
	const ULocalPlayer* LocalPlayer = Owner ? Owner->GetLocalPlayer<ULocalPlayer>() : nullptr;
	const TSharedPtr<const FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	return SlateUser && SlateUser->GetUserIndex() == static_cast<int32>(UserIndex);
}

void SKzInputDisplay::HandleKey(uint32 UserIndex, const FKey& Key, bool bDown)
{
	if (!IsOwnUser(UserIndex))
	{
		return;
	}
	if (!bDown)
	{
		Held.Remove(Key);
		return;
	}

	bool bWasHeld = false;
	Held.Add(Key, &bWasHeld);
	// Stick directions arrive as keys too: the left stick is logged from its axes, the right one is the camera
	if (!bWasHeld && !IsStickDirection(Key))
	{
		Log(Key);
	}
}

void SKzInputDisplay::HandleAxis(uint32 UserIndex, const FKey& Key, float Value)
{
	if (!IsOwnUser(UserIndex))
	{
		return;
	}
	Axes.Add(Key, Value);
	if (Key != EKeys::Gamepad_LeftX && Key != EKeys::Gamepad_LeftY)
	{
		return;
	}

	const FVector2f Stick(Axes.FindRef(EKeys::Gamepad_LeftX), Axes.FindRef(EKeys::Gamepad_LeftY));
	const float Tilt = Stick.Size();
	const float Angle = FMath::Atan2(Stick.Y, Stick.X);
	constexpr float Octant = UE_PI / 4.f;
	int32 Dir = StickDir;
	if (Tilt < 0.3f)
	{
		Dir = INDEX_NONE;
	}
	// The octant changes only well clear of the current one, so a stick resting on a boundary does not flood the tape
	else if (Tilt > 0.5f && (StickDir == INDEX_NONE || FMath::Abs(FMath::FindDeltaAngleRadians(StickDir * Octant, Angle)) > UE_PI / 6.f))
	{
		Dir = (FMath::RoundToInt(Angle / Octant) + 8) % 8;
	}
	if (Dir == StickDir)
	{
		return;
	}

	StickDir = Dir;
	ActiveStickId = INDEX_NONE;
	if (Dir != INDEX_NONE)
	{
		Log(FKey(), Dir);
		ActiveStickId = History.Last().Id;
	}
}

void SKzInputDisplay::HandleWheel(uint32 UserIndex, float Delta)
{
	if (IsOwnUser(UserIndex))
	{
		WheelTime = FPlatformTime::Seconds();
		Log(Delta > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown);
	}
}

void SKzInputDisplay::Log(const FKey& Key, int32 Dir)
{
	const double Now = FPlatformTime::Seconds();
	// Presses this close together were meant as one
	if (Dir == INDEX_NONE && !History.IsEmpty() && History.Last().StickDir == INDEX_NONE && Now - History.Last().Time <= ChordWindow)
	{
		History.Last().Keys.AddUnique(Key);
		return;
	}

	History.RemoveAll([Now](const FEntry& Entry) { return Now - Entry.Time > HistoryWindow; });
	if (History.Num() >= MaxEntries)
	{
		History.RemoveAt(0);
	}

	FEntry Entry;
	if (Key.IsValid())
	{
		Entry.Keys.Add(Key);
	}
	Entry.Time = Now;
	Entry.GapFrames = History.IsEmpty() ? INDEX_NONE : FMath::RoundToInt32((Now - History.Last().Time) * 30.0);
	Entry.StickDir = Dir;
	Entry.Id = NextId++;
	History.Add(MoveTemp(Entry));
}

bool SKzInputDisplay::IsHeld(const FEntry& Entry) const
{
	if (Entry.StickDir != INDEX_NONE)
	{
		return Entry.Id == ActiveStickId;
	}
	return Entry.Keys.ContainsByPredicate([this](const FKey& Key) { return Held.Contains(Key); });
}

int32 SKzInputDisplay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const UKzUIInputSubsystem* Owner = Subsystem.Get();
	if (!Owner)
	{
		return LayerId;
	}

	const UKzUIInputSettings* Settings = UKzUIInputSettings::Get();
	const EKzUIInputDevice Device = Owner->GetCurrentInputDevice();
	const float Band = Settings->bInputDisplayDeviceName ? PillBand : 0.f;
	const float Height = Band + BoxH + TapeGap + TapeH;

	// Size is a share of the player's screen height; the anchor picks one of nine spots, kept Offset away from the edges it touches
	const FVector2f Screen = AllottedGeometry.GetLocalSize();
	const float Scale = Settings->InputDisplaySize / 100.f * Screen.Y / Height;
	const FVector2f Size = FVector2f(BoxW, Height) * Scale;
	const FVector2f Offset(Settings->InputDisplayOffset);
	const int32 Anchor = static_cast<int32>(Settings->InputDisplayAnchor);
	const FVector2f Align(Anchor % 3 * 0.5f, Anchor / 3 * 0.5f);
	const FVector2f TopLeft = Offset + Align * (Screen - Size - Offset * 2.f);

	FKzInputDisplayPainter P(AllottedGeometry, OutDrawElements, LayerId, TopLeft - FVector2f(BoxX0, BoxY0 - Band) * Scale, Scale, Settings->InputDisplayOpacity / 100.f);

	if (Band > 0.f)
	{
		const FString Name = StaticEnum<EKzUIInputDevice>()->GetDisplayNameTextByValue(static_cast<int64>(Device)).ToString();
		const FVector2f Center(BoxX0 + BoxW / 2.f, BoxY0 - Band / 2.f);
		P.Box(LayerBack, Center, FVector2f(MeasureText(Name, 8.f).X + 12.f, 13.f), 6.5f, DarkColor);
		P.Text(LayerInk, Name, Center, 8.f, TextColor);
	}

	if (Device == EKzUIInputDevice::Keyboard)
	{
		PaintKeyboard(P);
	}
	else
	{
		PaintPad(P, Device);
	}
	PaintTape(P, Device);
	return LayerId + LayerCount;
}

void SKzInputDisplay::PaintPad(const FKzInputDisplayPainter& P, EKzUIInputDevice Device) const
{
	const FPadShape& Shape = GetPadShape();
	const bool bPlayStation = IsPlayStation(Device);
	const bool bSwitch = Device == EKzUIInputDevice::Switch;
	const auto Label = [Device](const FKey& Key)
	{
		TArray<FToken> Tokens;
		AddKeyTokens(Tokens, Key, Device);
		return Tokens;
	};

	P.Fill(LayerBack, Shape.Body, BodyColor);
	P.Lines(LayerBack, Shape.Outline, BodyColor, P.Pixel());

	// Triggers fill from the bottom as they travel; the Switch ones are digital
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FKey& Button = Side ? EKeys::Gamepad_RightTrigger : EKeys::Gamepad_LeftTrigger;
		float Value = bSwitch ? 0.f : FMath::Min(Axes.FindRef(Side ? EKeys::Gamepad_RightTriggerAxis : EKeys::Gamepad_LeftTriggerAxis), 1.f);
		if (Value <= 0.f && Held.Contains(Button))
		{
			Value = 1.f;
		}

		const FVector2f Center(PadX(Side ? 186.65f : 75.f), -11.f);
		const FVector2f Size(30.f, 14.f);
		P.Box(LayerBack, Center, Size, 6.f, ButtonColor);
		if (Value > 0.f)
		{
			const float Filled = Size.Y * Value;
			P.PushClip(Center + FVector2f(-Size.X / 2.f, Size.Y / 2.f - Filled), FVector2f(Size.X, Filled));
			P.Box(LayerPart, Center, Size, 6.f, OnColor);
			P.PopClip();
		}
		P.Tokens(LayerInk, Label(Button), Center, 10.f, InkColor(Value > 0.5f));
	}

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FKey& Shoulder = Side ? EKeys::Gamepad_RightShoulder : EKeys::Gamepad_LeftShoulder;
		const bool bOn = Held.Contains(Shoulder);
		P.Fill(LayerPart, Shape.Lobes[Side], PartColor(bOn));
		P.Lines(LayerPart, Shape.LobeOutlines[Side], PartColor(bOn), P.Pixel());
		P.Tokens(LayerInk, Label(Shoulder), FVector2f(PadX(Side ? 186.65f : 75.f), 7.f), 10.f, InkColor(bOn));
	}
	P.Lines(LayerOver, { FVector2f(Shape.SeparatorX[0], BumperLine), FVector2f(Shape.SeparatorX[1], BumperLine) }, DarkColor, 1.6f);

	const FVector2f FaceCenter(PadX(194.5f), 48.7f);
	const float FaceRadius = 8.5f * ButtonScale;
	const float FaceOffset = 16.4f + FaceRadius - 8.5f;
	for (int32 Face = 0; Face < 4; ++Face)
	{
		const FKey& Key = GetFaceKey(Face);
		const bool bOn = Held.Contains(Key);
		const FVector2f Center = FaceCenter + FaceDirs[Face] * FaceOffset;
		P.Circle(LayerPart, Center, FaceRadius, PartColor(bOn));
		P.Tokens(LayerInk, Label(Key), Center, 10.f, InkColor(bOn));
	}

	const auto Stick = [&](const FVector2f& Center, const FKey& AxisX, const FKey& AxisY, const FKey& Click)
	{
		FVector2f Value(Axes.FindRef(AxisX), -Axes.FindRef(AxisY));
		if (Value.SizeSquared() > 1.f)
		{
			Value.Normalize();
		}
		const bool bTilted = Value.Size() > 0.25f;
		const FVector2f Thumb = Center + Value * 6.5f * ButtonScale;
		P.Circle(LayerPart, Center, 14.f * ButtonScale, DarkColor);
		P.Circle(LayerThumb, Thumb, 7.5f * ButtonScale, PartColor(bTilted || Held.Contains(Click)));
		if (bTilted)
		{
			P.Lines(LayerInk, { Center, Thumb }, OnTextColor, 1.5f);
		}
	};

	const auto DPad = [&](const FVector2f& Center)
	{
		static const FKey Arms[] = { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Down };
		const float Width = 9.7f * ButtonScale;
		const float Length = 12.f * ButtonScale;
		P.Box(LayerPart, Center, FVector2f(Width), 2.f, ButtonColor);
		for (int32 Arm = 0; Arm < 4; ++Arm)
		{
			const FVector2f Dir = FaceDirs[Arm];
			const FVector2f Size = Dir.X != 0.f ? FVector2f(Length, Width) : FVector2f(Width, Length);
			P.Box(LayerPart, Center + Dir * (Width + Length) / 2.f, Size, 2.f, PartColor(Held.Contains(Arms[Arm])));
		}
	};

	// Xbox and Switch put the left stick above the d-pad, PlayStation the other way round
	const FVector2f TopLeft(PadX(63.75f), 48.02f);
	const FVector2f BottomLeft(PadX(102.56f), LowRow);
	const FVector2f BottomRight(PadX(159.09f), LowRow);
	Stick(bPlayStation ? BottomLeft : TopLeft, EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_LeftThumbstick);
	Stick(BottomRight, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY, EKeys::Gamepad_RightThumbstick);
	DPad(bPlayStation ? TopLeft : BottomLeft);

	// Guide, Home, capture and the touchpad have no standard key, so they never light up
	const bool bSelect = Held.Contains(EKeys::Gamepad_Special_Left);
	const bool bStart = Held.Contains(EKeys::Gamepad_Special_Right);
	if (bPlayStation)
	{
		P.Box(LayerPart, FVector2f(CX, 32.f), FVector2f(40.f * WidthScale, 24.f), 4.f, ButtonColor);
		P.Circle(LayerPart, FVector2f(PadX(100.f), 24.f), 3.5f * ButtonScale, PartColor(bSelect));
		P.Circle(LayerPart, FVector2f(PadX(161.65f), 24.f), 3.5f * ButtonScale, PartColor(bStart));
	}
	else if (bSwitch)
	{
		const FVector2f Minus(PadX(114.f), 36.f);
		const FVector2f Plus(PadX(147.65f), 36.f);
		P.Circle(LayerPart, Minus, 4.f * ButtonScale, PartColor(bSelect));
		P.Circle(LayerPart, Plus, 4.f * ButtonScale, PartColor(bStart));
		P.Glyph(LayerInk, EGlyph::Minus, 0, Minus, 7.f, InkColor(bSelect));
		P.Glyph(LayerInk, EGlyph::Plus, 0, Plus, 7.f, InkColor(bStart));
		P.Box(LayerPart, FVector2f(PadX(114.f), 54.f), FVector2f(8.f * ButtonScale), 2.f, ButtonColor);
		P.Circle(LayerPart, FVector2f(PadX(147.65f), 54.f), 4.5f * ButtonScale, ButtonColor);
	}
	else
	{
		P.Circle(LayerPart, FVector2f(PadX(115.f), 52.f), 4.f * ButtonScale, PartColor(bSelect));
		P.Circle(LayerPart, FVector2f(PadX(146.65f), 52.f), 4.f * ButtonScale, PartColor(bStart));
		P.Circle(LayerPart, FVector2f(CX, 30.f), 6.f * ButtonScale, ButtonColor);
	}
}

void SKzInputDisplay::PaintKeyboard(const FKzInputDisplayPainter& P) const
{
	// The mouse is there whenever the game binds it, even if menus ignore it
	const auto IsMouse = [](const FKey& Key) { return Key.IsMouseButton(); };
	const bool bMouse = Algo::AnyOf(BoundKeys, IsMouse) || Algo::AnyOf(Held, IsMouse);

	// Cropped to the part of the keyboard they span
	TArray<const FKeyCap*> Caps;
	FBox2f Bounds(ForceInit);
	for (const FKeyCap& Cap : GetKeyboardLayout())
	{
		if (BoundKeys.Contains(Cap.Key) || Held.Contains(Cap.Key))
		{
			Caps.Add(&Cap);
			Bounds += FVector2f(Cap.X, Cap.Y);
			Bounds += FVector2f(Cap.X + Cap.W, Cap.Y + 1.f);
		}
	}

	// The mouse is as tall as the keyboard, and both are centred together
	constexpr float Margin = 4.f;
	constexpr float MouseGap = 8.f;
	constexpr float MouseAspect = 46.f / 69.f;
	constexpr float MouseHeightAlone = 69.f;
	const FVector2f Area(BoxW - Margin * 2.f, BoxH - Margin * 2.f);
	const FVector2f BoxCenter(BoxX0 + BoxW / 2.f, BoxY0 + BoxH / 2.f);
	const FVector2f Extent = Caps.IsEmpty() ? FVector2f::ZeroVector : Bounds.GetSize();

	// In keys: the panel is the keys plus its border
	const FVector2f PanelKeys = Extent + FVector2f(6.f / 26.f);
	float Pitch = 0.f;
	if (!Caps.IsEmpty())
	{
		const float MouseKeys = bMouse ? PanelKeys.Y * MouseAspect : 0.f;
		Pitch = FMath::Min3(26.f, (Area.X - (bMouse ? MouseGap : 0.f)) / (PanelKeys.X + MouseKeys), Area.Y / PanelKeys.Y);
	}
	const FVector2f Panel = PanelKeys * Pitch;
	const float MouseHeight = Caps.IsEmpty() ? MouseHeightAlone : Panel.Y;
	const FVector2f MouseSize = bMouse ? FVector2f(MouseHeight * MouseAspect, MouseHeight) : FVector2f::ZeroVector;
	const float GroupWidth = Panel.X + MouseSize.X + (bMouse && !Caps.IsEmpty() ? MouseGap : 0.f);
	const float Left = BoxCenter.X - GroupWidth / 2.f;

	if (bMouse)
	{
		// Drawn at 46 x 69 and scaled to its height
		const float MouseScale = MouseHeight / MouseHeightAlone;
		const FVector2f Center(Left + GroupWidth - MouseSize.X / 2.f, BoxCenter.Y);
		const FVector2f Top = Center - FVector2f(0.f, MouseSize.Y / 2.f);
		const float MouseRadius = 20.f * MouseScale;
		const bool bWheel = Held.Contains(EKeys::MiddleMouseButton) || FPlatformTime::Seconds() - WheelTime < 0.15;
		P.Box(LayerBack, Center, MouseSize, MouseRadius, BodyColor);

		// Each button is the body's rounded top inset by a margin, on its side of the split
		const auto PaintButton = [&P, &Center, &Top, &MouseSize, MouseScale, MouseRadius](float Side, bool bOn)
		{
			const float Inset = 3.f * MouseScale;
			const float Split = 1.5f * MouseScale;
			const float Height = 25.f * MouseScale;
			const float Corner = 2.f * MouseScale;
			const float Radius = MouseRadius - Inset;
			const float Outer = MouseSize.X / 2.f - Inset;
			const float Bottom = Top.Y + Inset + Height;

			// Distance out from the middle, then height
			TArray<FVector2D> Shape = { FVector2D(Split, Top.Y + Inset) };
			const auto Arc = [&Shape](float ArcX, float ArcY, float ArcRadius, float FromDegrees)
			{
				constexpr int32 Steps = 12;
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					const float Angle = FMath::DegreesToRadians(FromDegrees + 90.f * Step / Steps);
					Shape.Add(FVector2D(ArcX + ArcRadius * FMath::Cos(Angle), ArcY + ArcRadius * FMath::Sin(Angle)));
				}
			};
			Arc(Outer - Radius, Top.Y + Inset + Radius, Radius, -90.f);
			Arc(Outer - Corner, Bottom - Corner, Corner, 0.f);
			Arc(Split + Corner, Bottom - Corner, Corner, 90.f);
			for (FVector2D& Point : Shape)
			{
				Point.X = Center.X + Side * Point.X;
			}

			P.Polygon(LayerPart, Shape, PartColor(bOn));
		};
		PaintButton(-1.f, Held.Contains(EKeys::LeftMouseButton));
		PaintButton(1.f, Held.Contains(EKeys::RightMouseButton));
		P.Box(LayerThumb, Top + FVector2f(0.f, 15.5f) * MouseScale, FVector2f(6.f, 12.f) * MouseScale, 3.f * MouseScale, bWheel ? OnColor : DarkColor);
	}

	if (Caps.IsEmpty())
	{
		return;
	}

	const FVector2f PanelCenter(Left + Panel.X / 2.f, BoxCenter.Y);
	const float Gap = Pitch * 3.f / 26.f;
	const FVector2f Corner = PanelCenter - Extent * Pitch / 2.f - Bounds.Min * Pitch;
	P.Box(LayerBack, PanelCenter, Panel, Pitch * 6.f / 26.f, BodyColor);

	for (const FKeyCap* Cap : Caps)
	{
		const bool bOn = Held.Contains(Cap->Key);
		const FVector2f Size(Cap->W * Pitch - Gap, Pitch - Gap);
		const FVector2f Center = Corner + FVector2f(Cap->X + Cap->W / 2.f, Cap->Y + 0.5f) * Pitch;
		P.Box(LayerPart, Center, Size, Pitch * 4.f / 26.f, PartColor(bOn));

		TArray<FToken> Tokens;
		AddKeyTokens(Tokens, Cap->Key, EKzUIInputDevice::Keyboard);
		float FontSize = Pitch * 0.4f;
		const float Width = FKzInputDisplayPainter::TokensWidth(Tokens, FontSize);
		if (Width > Size.X - 2.f)
		{
			FontSize *= (Size.X - 2.f) / Width;
		}
		P.Tokens(LayerInk, Tokens, Center, FontSize, InkColor(bOn));
	}
}

void SKzInputDisplay::PaintTape(FKzInputDisplayPainter& P, EKzUIInputDevice Device) const
{
	const FVector2f TopLeft(BoxX0, BoxY0 + BoxH + TapeGap);
	const FVector2f Size(BoxW, TapeH);
	P.Box(LayerBack, TopLeft + Size / 2.f, Size, 6.f, DarkColor.CopyWithNewOpacity(0.85f));

	// Newest on the right, placed by age so the gaps read as time; a chip that would overlap the next one is pushed left
	const float Left = TopLeft.X + 4.f;
	const float Right = TopLeft.X + Size.X - 4.f;
	const float Speed = (Right - Left) / static_cast<float>(HistoryWindow);
	const double Now = FPlatformTime::Seconds();
	float Limit = Right;

	P.PushClip(TopLeft, Size);
	for (int32 Index = History.Num() - 1; Index >= 0; --Index)
	{
		const FEntry& Entry = History[Index];
		const float Age = static_cast<float>(Now - Entry.Time);
		const float ChipRight = FMath::Min(Right - Age * Speed, Limit);
		if (Age > HistoryWindow || ChipRight < Left)
		{
			break;
		}

		TArray<FToken> Tokens;
		if (Entry.StickDir != INDEX_NONE)
		{
			Tokens.Add(GlyphToken(EGlyph::Arrow, Entry.StickDir));
		}
		for (const FKey& Key : Entry.Keys)
		{
			if (!Tokens.IsEmpty())
			{
				Tokens.Add(WordToken(TEXT("+")));
			}
			AddKeyTokens(Tokens, Key, Device);
		}

		// With a shaft, a direction reads at a glance
		for (FToken& Token : Tokens)
		{
			if (Token.Glyph == EGlyph::Arrow)
			{
				Token.Glyph = EGlyph::SolidArrow;
			}
		}

		const float Width = FKzInputDisplayPainter::TokensWidth(Tokens, 10.f) + 12.f;
		const FVector2f Center(ChipRight - Width / 2.f, TopLeft.Y + 15.f);
		const bool bOn = IsHeld(Entry);
		Limit = ChipRight - Width - 3.f;

		P.Alpha = 1.f - 0.65f * Age / static_cast<float>(HistoryWindow);
		P.Box(LayerPart, Center, FVector2f(Width, 20.f), 10.f, PartColor(bOn));
		P.Tokens(LayerInk, Tokens, Center, 10.f, InkColor(bOn));
		if (Entry.GapFrames != INDEX_NONE)
		{
			P.Text(LayerInk, FString::Printf(TEXT("+%df"), Entry.GapFrames), FVector2f(Center.X, TopLeft.Y + 32.f), 8.f, TextColor.CopyWithNewOpacity(0.7f));
		}
	}
	P.Alpha = 1.f;
	P.PopClip();
}