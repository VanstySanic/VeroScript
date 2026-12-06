' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace App
	Public Partial Class Child
		Private scoreValue As Integer

		Public Property Score As Integer
			Get
				Return scoreValue
			End Get
			Set(value As Integer)
				scoreValue = value
			End Set
		End Property

		Public Sub SetFieldByRef()
			Increment(Me.scoreValue, ChangeScore(), Me.scoreValue)
		End Sub

		Private Function ChangeScore() As Integer
			scoreValue = 50
			Return 1
		End Function

		Private Shared Sub Increment(ByRef first As Integer, amount As Integer, ByRef second As Integer)
			first += amount
			second += 1
		End Sub
	End Class
End Namespace
