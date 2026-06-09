#include "AnimNotify_ReleaseAxe.h"
#include "GOW_AxeThrowCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotify_ReleaseAxe::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (MeshComp && MeshComp->GetOwner())
	{
		AGOW_AxeThrowCharacter* Character = Cast<AGOW_AxeThrowCharacter>(MeshComp->GetOwner());
		if (Character)
		{
			Character->ReleaseAxe();
		}
	}
}
