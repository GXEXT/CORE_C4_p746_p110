#pragma once
#include <wchar.h>
// Only unparameterized IL messages with matching explicit text in both
// server projects. EP30 Global receives plain text over the announcement channel.
namespace Wire110
{
    inline const wchar_t* ServerText(int id)
    {
        switch(id)
        {
        case 2500:return L"You cannot use trade while your pet is summoned!";
        case 2501:return L"You cannot trade with character who got a summoned pet!";
        case 2502:return L"You cannot give this item to pet!";
        case 2503:return L"Your character has been locked!";
        case 2504:return L"Please enter 4 digits to create new PIN:";
        case 2505:return L"Please enter the PIN code to unlock your character:";
        case 2506:return L"Your character has been unlocked!";
        case 2507:return L"PIN code doesn't match!";
        case 2508:return L"Invalid character!";
        case 2509:return L"Invalid PIN length!";
        case 2510:return L"Please confirm your new PIN code:";
        case 2511:return L"You've reached PIN code attempt limit!";
        case 2512:return L"The effects of Spawn Protection flow through you.";
        case 2513:return L"The effect of Spawn Protection has been removed.";
        case 2519:return L"You cannot add any more points to this attribute.";
        case 2520:return L"You've increased one of your base attribute.";
        case 2521:return L"You don't have any bonus points to distribute.";
        case 2522:return L"You don't have enough item(s) to pay for rebirth.";
        case 2523:return L"You have reached rebirths limit.";
        case 2524:return L"Your level is to low to perform a rebirth.";
        case 2525:return L"You don't have enough item(s) to acquire AIO status!";
        case 2526:return L"Congratulations! You have acquired AIO status!";
        case 2527:return L"Your level is too low to acquire AIO status!";
        case 2528:return L"This AIO option is disabled!";
        case 2529:return L"AIO status can be acquired only in main class!";
        case 2530:return L"You already have AIO status!";
        case 2531:return L"Your AIO status will be removed shortly.";
        case 2532:return L"Please switch to your main class.";
        case 2533:return L"You have to be AIO character in order to use this option!";
        case 2534:return L"Your AIO status just expired!";
        case 2537:return L"You have no time left in this instance zone.";
        case 2538:return L"You don't have enough item(s) to change the class.";
        case 2539:return L"Your level is too low. Please come back when your level will be 76 or above.";
        case 2540:return L"This class cannot be acquired through Class Manager.";
        case 2541:return L"Your level is too low. Please come back when your level will be 40 or above.";
        case 2542:return L"Your level is too low. Please come back when your level will be 20 or above.";
        case 2543:return L"You cannot change class anymore!";
        case 2545:return L"Congratulations! You've became a noblesse.";
        case 2546:return L"You don't have enough item(s) to become a nobless.";
        case 2547:return L"Your subclass have to be at level 75 or above to become a nobless.";
        case 2548:return L"In order to become a nobless please switch to your subclass.";
        case 2549:return L"You already have a nobless status.";
        case 2550:return L"Congratulations! You've finished Sub Class Quest.";
        case 2551:return L"You dont' have enough item(s) to acquire Sub Class Quest.";
        case 2552:return L"Your level have to be 75 or above to be able to acquire sub class.";
        case 2554:return L"Fixed time:.";
        case 2558:return L"Your character level is to low.";
        case 2559:return L"Your character level is to high.";
        case 2560:return L"You cannot use this teleport during the castle siege.";
        case 2561:return L"You cannot use this teleport while participing in olympiad games!";
        case 2562:return L"You cannot use teleport in combat mode!";
        case 2563:return L"You don't have enough adena to pay for our service!";
        case 2564:return L"You don't have enough item(s) to pay for our service!";
        case 2565:return L"You have entered a Mining Zone.";
        case 2566:return L"You have left a Mining Zone.";
        case 2567:return L"You have to be alive to continue!";
        case 2568:return L"You have already made a stacked class!";
        case 2569:return L"You have to finish 3rd class quest to be able to stack another class!";
        case 2570:return L"You've got too low level to be able to stack the class!";
        case 2571:return L"You don't have enough item(s) to pay for switching the class!";
        case 2572:return L"You don't have a stacked class!";
        case 2573:return L"You don't have enough item(s) to remove the stacked class!";
        case 2574:return L"Only noble characters are allowed in this zone.";
        case 2577:return L"You cannot participe in TvT event at the moment.";
        case 2578:return L"Only alive players can participe in TvT event.";
        case 2579:return L"You cannot participe in TvT event while being in current location!";
        case 2580:return L"You've been unregistered from TvT event.";
        case 2581:return L"You cannot unregister from TvT event at the moment.";
        case 2582:return L"The Cursed Weapon owner cannot participe in TvT event.";
        case 2584:return L"You've been registered in TvT event.";
        case 2585:return L"You don't have enough item(s).";
        case 2587:return L"Your level is too high to participe in TvT event.";
        case 2588:return L"Your level is too low to participe in TvT event.";
        case 2589:return L"You already are participing in TvT event.";
        case 2592:return L"Your level is too low to be married!";
        case 2593:return L"Your level is too high to be married!";
        case 2594:return L"You cannot engage/marry anyone at the moment!";
        case 2595:return L"The penalty for breaking your last relationship didn't pass yet.";
        case 2596:return L"Congratulation! Your engagement has been accepted!";
        case 2597:return L"Congratulation! You're now engaged.";
        case 2598:return L"Your friend rejected your engagement!";
        case 2599:return L"Your partner have to be online!";
        case 2600:return L"Your partner doesn't meet requirements!";
        case 2601:return L"Homo marriages are not allowed in this server!";
        case 2602:return L"You can engage only players from your friendlist!";
        case 2603:return L"Your partner have to be online in order to get engaged!";
        case 2604:return L"You're now asking your partner if he/she will marry you...";
        case 2605:return L"Your partner have to equip Formal Wear!";
        case 2606:return L"In order to continue please equip Formal Wear!";
        case 2607:return L"Your partner doesn't have enough required items!";
        case 2608:return L"You don't have enough required items!";
        case 2609:return L"Your partner is too far away from you!";
        case 2610:return L"Seems like your partner isn't engaged with you at the moment.";
        case 2611:return L"You can marry players from your friendlist only!";
        case 2612:return L"Your partner have to be online in order to get married!";
        case 2613:return L"In order to get married you have to engage first!";
        case 2614:return L"Congratulation! You're now married!";
        case 2615:return L"Your partner isn't ready yet to be married!";
        case 2616:return L"You're no longer in relationship with your partner!";
        case 2617:return L"Go to love reuse delay didn't pass yet!";
        case 2618:return L"Your love is engaged in fight or in a zone that forbids teleportation!";
        case 2619:return L"You cannot teleport to your love in current state!";
        case 2620:return L"You have to be married in order to get .gotolove command working.";
        case 2648:return L"You don't have any party in order to register on event.";
        case 2649:return L"Only Party Leader can register on event.";
        case 2650:return L"Your party has been registered into the event.";
        case 2651:return L"You don't have any party in order to un-register on event.";
        case 2652:return L"Only Party Leader can un-register on event.";
        case 2653:return L"Your party has been un-registered into the event.";
        case 2654:return L"You've been registered in Korean Event.";
        case 2657:return L"You have been choosen to play on Korean Event.";
        case 2658:return L"Unfortunately you wont participate on the event.";
        default:return 0;
        }
    }

    inline bool CustomNotice(int id)
    {
        // IlExt.ini, CAutoAnnounce and the native red/green notice wrappers.
        switch(id)
        {
        case 2801:case 2901:case 2902:case 2903:case 2906:case 2907:
        case 2909:case 2913:case 2914:case 2920:return true;
        default:return false;
        }
    }
}
